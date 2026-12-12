#include <ESP32Servo.h>
#include "HX711.h"
#include <math.h>

// =====================================================
//  VISIOBIN ESP32 FIRMWARE
//
//  Protokol serial (115200 baud) dengan Raspberry Pi:
//    RPi -> ESP32 : satu perintah teks per baris, mis. "CLASSIFY:ORGANIK\n"
//    ESP32 -> RPi : baris JSON untuk mesin, baris lain = log untuk manusia
//      {"type":"telemetry", ...}               tiap intervalBaca
//      {"type":"servo_done","direction":...}   setelah servo bergerak
//  uart_bridge.py hanya memproses baris JSON, baris log diabaikan.
// =====================================================

// =====================================================
//                    KONFIGURASI SERVO
// =====================================================
Servo myservo;
// GPIO13: pin tempat kabel sinyal servo terpasang di board.
const int servoPin = 13;

// Servo posisi (mulai datar di tengah 90):
// KANAN: bergerak 45 derajat ke kanan, tahan 1 detik, lalu 45 derajat ke kiri.
// KIRI : bergerak 45 derajat ke kiri,  tahan 1 detik, lalu 45 derajat ke kanan.
// Servo 360 (continuous rotation):
//   90  = berhenti
//   >90 = putar kanan
//   <90 = putar kiri
const int servoStop       = 90;
const int servoKanan      = 120;
const int servoKiri       = 60;
int durasiPutarMs         = 700;   // lama putar satu arah (ms)
int jedaTahanDetik        = 1;     // detik berhenti sebelum putar balik

// =====================================================
//                    SENSOR GAS MQ-137
// =====================================================
// PERHATIAN: pin ADC ESP32 maks 3.3V. Jika modul MQ-137 diberi 5V,
// pasang pembagi tegangan (mis. 10k/20k) di keluaran AO.
const int pinMQ137 = 34;

// =====================================================
//                    PIN LOAD CELL / HX711
// =====================================================

// LC1 - ANORGANIK
const int DOUT1 = 25;
const int CLK1  = 32;
HX711 scale1;

// LC2 - ORGANIK
const int DOUT2 = 26;
const int CLK2  = 33;
HX711 scale2;

// =====================================================
//                    KALIBRASI LOAD CELL
// =====================================================
// TODO: kalibrasi tiap load cell dengan beban yang beratnya diketahui.
float calibration_factor_1 = -4000.0;
float calibration_factor_2 = -4000.0;

const float zero_threshold = 5.0;

// Jumlah sampel per pembacaan. HX711 ~10 sampel/detik, jadi
// 3 sampel ~300 ms per load cell (sebelumnya 10 sampel ~1 detik).
const byte jumlahSampel = 3;
const unsigned long timeoutHX711 = 300;

bool scale1_ok = false;
bool scale2_ok = false;

// =====================================================
//                    INTERVAL SENSOR
// =====================================================
unsigned long waktuLalu = 0;
const unsigned long intervalBaca = 2000;
unsigned long readCounter = 0;

// =====================================================
//                    BUFFER PERINTAH SERIAL
// =====================================================
const size_t panjangMaksPerintah = 64;
char bufferPerintah[panjangMaksPerintah + 1];
size_t panjangPerintah = 0;
bool perintahKepanjangan = false;

// =====================================================
//                    HEADER
// =====================================================
void printHeader() {
  Serial.println();
  Serial.println("============================================================");
  Serial.println("                 VISIOBIN ESP32 SYSTEM");
  Serial.println("============================================================");
  Serial.println("Board      : ESP32");
  Serial.println("Baudrate   : 115200");
  Serial.print("Servo Pin  : GPIO ");
  Serial.println(servoPin);
  Serial.println("MQ-137 Pin : GPIO 34");
  Serial.println("LC1        : DOUT GPIO 25 | CLK GPIO 32 (ANORGANIK)");
  Serial.println("LC2        : DOUT GPIO 26 | CLK GPIO 33 (ORGANIK)");
  Serial.println("============================================================");
  Serial.println();
}

// =====================================================
//                    DAFTAR PERINTAH
// =====================================================
void printCommandList() {
  Serial.println("------------------------------------------------------------");
  Serial.println("PERINTAH SERIAL");
  Serial.println("------------------------------------------------------------");
  Serial.println("CLASSIFY:ORGANIK / ORGANIC      -> Servo kanan");
  Serial.println("CLASSIFY:ANORGANIK / INORGANIC  -> Servo kiri");
  Serial.println("KIRI / LEFT                     -> Test servo kiri");
  Serial.println("KANAN / RIGHT                   -> Test servo kanan");
  Serial.println("TENGAH / CENTER / RESET         -> Servo berhenti (90)");
  Serial.println("PUTAR <ms>                      -> Lama putar satu arah");
  Serial.println("JEDA <detik>                    -> Lama berhenti sebelum balik");
  Serial.println("ANGLE <0-180>                   -> Tulis nilai servo langsung");
  Serial.println("TARE                            -> Tare semua load cell");
  Serial.println("TARE1                           -> Tare LC1 (ANORGANIK)");
  Serial.println("TARE2                           -> Tare LC2 (ORGANIK)");
  Serial.println("STATUS                          -> Status sistem");
  Serial.println("HELP                            -> Daftar perintah");
  Serial.println("------------------------------------------------------------");
  Serial.println();
}

// =====================================================
//                    STATUS SISTEM
// =====================================================
void printSystemStatus() {
  Serial.println();
  Serial.println("+----------------------------------------------------------+");
  Serial.println("|                    SYSTEM STATUS                         |");
  Serial.println("+----------------------------------------------------------+");

  Serial.print("| Servo Pin             : GPIO ");
  Serial.println(servoPin);

  Serial.print("| Lama putar per arah   : ");
  Serial.print(durasiPutarMs);
  Serial.println(" ms");

  Serial.print("| Jeda sebelum balik    : ");
  Serial.print(jedaTahanDetik);
  Serial.println(" detik");

  Serial.print("| MQ-137 Pin            : GPIO ");
  Serial.println(pinMQ137);

  Serial.print("| LC1 DOUT / CLK        : GPIO ");
  Serial.print(DOUT1);
  Serial.print(" / GPIO ");
  Serial.println(CLK1);

  Serial.print("| LC1 Status            : ");
  Serial.println(scale1_ok ? "READY" : "NOT READY");

  Serial.print("| LC1 Calibration       : ");
  Serial.println(calibration_factor_1, 2);

  Serial.println("|----------------------------------------------------------|");

  Serial.print("| LC2 DOUT / CLK        : GPIO ");
  Serial.print(DOUT2);
  Serial.print(" / GPIO ");
  Serial.println(CLK2);

  Serial.print("| LC2 Status            : ");
  Serial.println(scale2_ok ? "READY" : "NOT READY");

  Serial.print("| LC2 Calibration       : ");
  Serial.println(calibration_factor_2, 2);

  Serial.println("|----------------------------------------------------------|");

  Serial.print("| Zero Threshold        : ");
  Serial.print(zero_threshold, 2);
  Serial.println(" gram");

  Serial.print("| Sampel per baca       : ");
  Serial.println(jumlahSampel);

  Serial.println("+----------------------------------------------------------+");
  Serial.println();
}

// =====================================================
//                    FUNGSI SERVO
// =====================================================
// arah = +1 untuk KANAN, -1 untuk KIRI.
// Servo 360 hanya bisa berputar, jadi satu perintah berarti:
//   putar ke arah perintah selama durasiPutarMs -> stop -> jeda -> putar balik -> stop.
void gerakServo(int arah, const char* label, const char* arahTeks, const char* direction) {
  int kecepatanAwal  = (arah > 0) ? servoKanan : servoKiri;
  int kecepatanBalik = (arah > 0) ? servoKiri  : servoKanan;
  const char* balikTeks = (arah > 0) ? "KIRI" : "KANAN";

  Serial.print("[SERVO] ");
  Serial.print(label);
  Serial.print(" - putar ");
  Serial.print(arahTeks);
  Serial.print(" ");
  Serial.print(durasiPutarMs);
  Serial.println(" ms");

  // 1) Putar ke arah perintah
  myservo.write(kecepatanAwal);
  delay(durasiPutarMs);

  // 2) Stop dan tahan
  myservo.write(servoStop);
  Serial.print("[SERVO] stop, tahan ");
  Serial.print(jedaTahanDetik);
  Serial.println(" detik");
  delay((unsigned long)jedaTahanDetik * 1000UL);

  // 3) Putar balik ke arah sebaliknya
  Serial.print("[SERVO] putar balik ke ");
  Serial.print(balikTeks);
  Serial.print(" ");
  Serial.print(durasiPutarMs);
  Serial.println(" ms");
  myservo.write(kecepatanBalik);
  delay(durasiPutarMs);

  // 4) Stop
  myservo.write(servoStop);
  Serial.println("[OK] Servo berhenti");

  // JSON untuk Raspberry Pi
  Serial.print("{\"type\":\"servo_done\",\"direction\":\"");
  Serial.print(direction);
  Serial.println("\"}");
}

void gerakOrganik()   { gerakServo(+1, "ORGANIK", "KANAN", "organic"); }
void gerakAnorganik() { gerakServo(-1, "ANORGANIK", "KIRI", "inorganic"); }
void gerakKiri()      { gerakServo(-1, "TEST", "KIRI", "left"); }
void gerakKanan()     { gerakServo(+1, "TEST", "KANAN", "right"); }

void servoBerhenti() {
  myservo.write(servoStop);
  Serial.println("[OK] Servo berhenti (90)");
}

// =====================================================
//                    BACA LOAD CELL
// =====================================================
// Mengembalikan berat (gram). Jika HX711 tidak siap, ok = false dan
// berat = 0.
float bacaLoadCell(HX711& scale, bool& ok) {
  if (!scale.wait_ready_timeout(timeoutHX711)) {
    ok = false;
    return 0.0;
  }

  float berat = scale.get_units(jumlahSampel);
  ok = true;

  if (fabs(berat) < zero_threshold) {
    berat = 0.0;
  }

  return berat;
}

// =====================================================
//                    TARE LOAD CELL
// =====================================================
void tareLoadCell(HX711& scale, bool& ok, const char* nama, const char* pinInfo) {
  Serial.print("[TARE] ");
  Serial.print(nama);
  Serial.println(": kosongkan timbangan, jangan disentuh.");

  if (scale.wait_ready_timeout(3000)) {
    scale.tare(30);
    ok = true;
    Serial.print("[OK] Tare ");
    Serial.print(nama);
    Serial.println(" selesai.");
  } else {
    ok = false;
    Serial.print("[ERROR] ");
    Serial.print(nama);
    Serial.print(" gagal tare. Periksa ");
    Serial.print(pinInfo);
    Serial.println(", VCC, GND.");
  }
}

void tareLoadCell1() {
  tareLoadCell(scale1, scale1_ok, "LC1 ANORGANIK", "DT GPIO25, SCK GPIO32");
}

void tareLoadCell2() {
  tareLoadCell(scale2, scale2_ok, "LC2 ORGANIK", "DT GPIO26, SCK GPIO33");
}

void tareSemua() {
  Serial.println();
  Serial.println("============================================================");
  Serial.println("                  TARE SEMUA LOAD CELL");
  Serial.println("============================================================");
  Serial.println("Pastikan kedua platform kosong dan tidak disentuh.");

  delay(2000);
  tareLoadCell1();
  delay(500);
  tareLoadCell2();

  Serial.println("============================================================");
  Serial.println("                  TARE SELESAI");
  Serial.println("============================================================");
}

// =====================================================
//                    INISIALISASI HX711
// =====================================================
void initLoadCell(HX711& scale, bool& ok, int dout, int clk, float calibration,
                  const char* nama) {
  Serial.println();
  Serial.print("[SETUP] Inisialisasi HX711 ");
  Serial.print(nama);
  Serial.print(" (DOUT GPIO ");
  Serial.print(dout);
  Serial.print(", CLK GPIO ");
  Serial.print(clk);
  Serial.println(")...");

  scale.begin(dout, clk);
  scale.set_scale(calibration);

  if (scale.wait_ready_timeout(3000)) {
    Serial.print("[INFO] ");
    Serial.print(nama);
    Serial.println(" terdeteksi, melakukan tare...");
    scale.tare(30);
    ok = true;
    Serial.print("[OK] ");
    Serial.print(nama);
    Serial.println(" READY");
  } else {
    ok = false;
    Serial.print("[WARNING] ");
    Serial.print(nama);
    Serial.println(" NOT READY");
    Serial.print("[CHECK] Periksa DOUT GPIO");
    Serial.print(dout);
    Serial.print(", CLK GPIO");
    Serial.print(clk);
    Serial.println(", VCC dan GND");
  }
}

// =====================================================
//                    PROSES PERINTAH
// =====================================================
void prosesPerintah(String perintah) {
  perintah.trim();
  if (perintah.length() == 0) {
    return;
  }
  perintah.toUpperCase();

  Serial.print("[DEBUG] Perintah diterima: <");
  Serial.print(perintah);
  Serial.println(">");

  if (perintah == "CLASSIFY:ORGANIK" || perintah == "CLASSIFY:ORGANIC") {
    gerakOrganik();

  } else if (perintah == "CLASSIFY:ANORGANIK" || perintah == "CLASSIFY:INORGANIC") {
    gerakAnorganik();

  } else if (perintah == "KIRI" || perintah == "LEFT") {
    gerakKiri();

  } else if (perintah == "KANAN" || perintah == "RIGHT") {
    gerakKanan();

  } else if (perintah.startsWith("PUTAR ")) {
    int sp = perintah.indexOf(' ');
    int n = perintah.substring(sp + 1).toInt();
    if (n < 50) n = 50;
    if (n > 3000) n = 3000;
    durasiPutarMs = n;
    Serial.print("[OK] Lama putar sekarang ");
    Serial.print(durasiPutarMs);
    Serial.println(" ms");

  } else if (perintah.startsWith("JEDA ")) {
    int sp = perintah.indexOf(' ');
    int n = perintah.substring(sp + 1).toInt();
    if (n < 0) n = 0;
    if (n > 30) n = 30;
    jedaTahanDetik = n;
    Serial.print("[OK] Jeda tahan sekarang ");
    Serial.print(jedaTahanDetik);
    Serial.println(" detik");

  } else if (perintah.startsWith("ANGLE ")) {
    int sp = perintah.indexOf(' ');
    int n = perintah.substring(sp + 1).toInt();
    if (n < 0) n = 0;
    if (n > 180) n = 180;
    myservo.write(n);
    Serial.print("[OK] Servo ditulis ");
    Serial.print(n);
    Serial.println(" (90 stop, >90 kanan, <90 kiri)");

  } else if (perintah == "TENGAH" || perintah == "CENTER" || perintah == "RESET" || perintah == "STOP") {
    servoBerhenti();

  } else if (perintah == "TARE") {
    tareSemua();

  } else if (perintah == "TARE1") {
    tareLoadCell1();

  } else if (perintah == "TARE2") {
    tareLoadCell2();

  } else if (perintah == "STATUS") {
    printSystemStatus();

  } else if (perintah == "HELP") {
    printCommandList();

  } else {
    Serial.print("[WARNING] Perintah tidak dikenal: ");
    Serial.println(perintah);
    Serial.println("[INFO] Ketik HELP untuk daftar perintah.");
  }
}

// Baca serial tanpa blocking. Setiap baris lengkap diproses berurutan,
// jadi perintah yang datang berdekatan tidak ada yang dibuang.
void bacaSerial() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();

    if (c == '\n' || c == '\r') {
      if (perintahKepanjangan) {
        Serial.println("[WARNING] Perintah terlalu panjang, diabaikan.");
      } else if (panjangPerintah > 0) {
        bufferPerintah[panjangPerintah] = '\0';
        prosesPerintah(String(bufferPerintah));
      }
      panjangPerintah = 0;
      perintahKepanjangan = false;

    } else if (panjangPerintah < panjangMaksPerintah) {
      bufferPerintah[panjangPerintah++] = c;

    } else {
      perintahKepanjangan = true;
    }
  }
}

// =====================================================
//                    SENSOR SNAPSHOT
// =====================================================
void bacaSensor() {
  readCounter++;

  // MQ-137
  int nilaiMQ = analogRead(pinMQ137);
  float teganganMQ = nilaiMQ * (3.3 / 4095.0);

  // Load cell. Baca serial di antaranya supaya perintah servo
  // tidak menunggu terlalu lama.
  float berat_anorganik = bacaLoadCell(scale1, scale1_ok);
  bacaSerial();
  float berat_organik = bacaLoadCell(scale2, scale2_ok);

  float totalBerat = berat_organik + berat_anorganik;

  // Tabel untuk Serial Monitor
  Serial.println();
  Serial.println("+----------------------------------------------------------+");
  Serial.println("|                    SENSOR SNAPSHOT                       |");
  Serial.println("+----------------------------------------------------------+");

  Serial.print("| Read #                 : ");
  Serial.println(readCounter);

  Serial.print("| MQ-137 Raw ADC         : ");
  Serial.println(nilaiMQ);

  Serial.print("| MQ-137 Voltage         : ");
  Serial.print(teganganMQ, 3);
  Serial.println(" V");

  Serial.println("|----------------------------------------------------------|");

  Serial.print("| LC1 Anorganik          : ");
  if (scale1_ok) {
    Serial.print(berat_anorganik, 2);
    Serial.println(" gram");
  } else {
    Serial.println("ERROR - HX711 NOT READY");
  }

  Serial.print("| LC2 Organik            : ");
  if (scale2_ok) {
    Serial.print(berat_organik, 2);
    Serial.println(" gram");
  } else {
    Serial.println("ERROR - HX711 NOT READY");
  }

  Serial.print("| Total Berat            : ");
  Serial.print(totalBerat, 2);
  Serial.println(" gram");

  Serial.println("+----------------------------------------------------------+");

  // JSON untuk Raspberry Pi / backend (satu baris, dibaca uart_bridge.py)
  Serial.print("{\"type\":\"telemetry\"");
  Serial.print(",\"read\":");
  Serial.print(readCounter);
  Serial.print(",\"mq137\":");
  Serial.print(nilaiMQ);
  Serial.print(",\"mq137_voltage\":");
  Serial.print(teganganMQ, 3);
  Serial.print(",\"weight_org\":");
  Serial.print(berat_organik, 2);
  Serial.print(",\"weight_inorg\":");
  Serial.print(berat_anorganik, 2);
  Serial.print(",\"total_weight\":");
  Serial.print(totalBerat, 2);
  Serial.print(",\"lc1_ready\":");
  Serial.print(scale1_ok ? "true" : "false");
  Serial.print(",\"lc2_ready\":");
  Serial.print(scale2_ok ? "true" : "false");
  Serial.println("}");
}

// =====================================================
//                    SETUP
// =====================================================
void setup() {
  Serial.begin(115200);
  delay(2000);

  printHeader();

  // Servo
  Serial.println("[SETUP] Inisialisasi servo...");

  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  ESP32PWM::allocateTimer(2);
  ESP32PWM::allocateTimer(3);

  myservo.setPeriodHertz(50);
  myservo.attach(servoPin, 1000, 2000);
  myservo.write(servoStop);

  Serial.print("[OK] Servo siap di GPIO ");
  Serial.println(servoPin);

  // MQ-137
  Serial.println();
  Serial.println("[SETUP] Inisialisasi MQ-137...");
  pinMode(pinMQ137, INPUT);
  Serial.print("[OK] MQ-137 siap di GPIO ");
  Serial.println(pinMQ137);

  // Load cell
  initLoadCell(scale1, scale1_ok, DOUT1, CLK1, calibration_factor_1, "LC1 ANORGANIK");
  initLoadCell(scale2, scale2_ok, DOUT2, CLK2, calibration_factor_2, "LC2 ORGANIK");

  // Buang data serial yang masuk selama setup (mis. noise saat boot)
  while (Serial.available() > 0) {
    Serial.read();
  }

  Serial.println();
  Serial.println("============================================================");
  Serial.println("                    SISTEM SIAP");
  Serial.println("============================================================");

  printCommandList();
  printSystemStatus();
}

// =====================================================
//                    LOOP
// =====================================================
void loop() {
  bacaSerial();

  unsigned long waktuSekarang = millis();
  if (waktuSekarang - waktuLalu >= intervalBaca) {
    waktuLalu = waktuSekarang;
    bacaSensor();
  }
}
