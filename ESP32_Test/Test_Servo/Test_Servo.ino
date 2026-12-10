#include <ESP32Servo.h>

// =====================================================
//  TES SERVO MANUAL - VISIOBIN (debug saja, bukan firmware utama)
//
//  Kabel:
//    Kuning/oranye (sinyal) -> GPIO13 di ESP32
//    Merah                  -> +5V adaptor terpisah
//    Hitam/cokelat          -> - adaptor
//    - adaptor              -> GND ESP32 (common ground, wajib)
//
//  Serial Monitor: 115200 baud, akhiri perintah dengan Newline
//  Perintah: angka 0-180, KANAN, KIRI, TENGAH, SWEEP, HELP
//  Posisi DITAHAN (tidak kembali ke tengah), supaya gampang dites.
// =====================================================

Servo myservo;
const int SERVO_PIN = 13;   // <-- ubah angka ini kalau mau pindah pin sinyal

int sudut = 90;
bool sweep = false;
int arahSweep = 1;

void cetakBantuan() {
  Serial.println("Perintah:");
  Serial.println("  45 / 90 / 135     -> ke sudut itu dan ditahan");
  Serial.println("  KANAN             -> 120 derajat");
  Serial.println("  KIRI              -> 60 derajat");
  Serial.println("  TENGAH            -> 90 derajat");
  Serial.println("  SWEEP             -> nyala/matikan sapuan 45<->135");
  Serial.println("  HELP              -> bantuan ini");
}

void gerakKe(int target, const char* nama) {
  sudut = constrain(target, 0, 180);
  myservo.write(sudut);
  Serial.print("[SERVO] ");
  Serial.print(nama);
  Serial.print(" -> ");
  Serial.print(sudut);
  Serial.println(" derajat (ditahan)");
}

void prosesPerintah(String p) {
  p.trim();
  if (p.length() == 0) return;
  p.toUpperCase();

  if (p == "KANAN" || p == "K") {
    sweep = false;
    gerakKe(120, "KANAN");
  } else if (p == "KIRI" || p == "I") {
    sweep = false;
    gerakKe(60, "KIRI");
  } else if (p == "TENGAH" || p == "T") {
    sweep = false;
    gerakKe(90, "TENGAH");
  } else if (p == "SWEEP" || p == "S") {
    sweep = !sweep;
    Serial.println(sweep ? "[SWEEP] ON 45<->135" : "[SWEEP] OFF");
  } else if (p == "HELP" || p == "H") {
    cetakBantuan();
  } else if (isdigit(p[0])) {
    int v = p.toInt();
    if (v >= 0 && v <= 180) {
      sweep = false;
      gerakKe(v, "ANGKA");
    } else {
      Serial.println("[WARN] sudut harus 0-180");
    }
  } else {
    Serial.println("[WARN] perintah tidak dikenal, ketik HELP");
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);

  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  ESP32PWM::allocateTimer(2);
  ESP32PWM::allocateTimer(3);
  myservo.setPeriodHertz(50);
  myservo.attach(SERVO_PIN, 1000, 2000);
  myservo.write(90);

  Serial.println("\nTES SERVO MANUAL siap di GPIO13");
  cetakBantuan();
}

void loop() {
  if (Serial.available() > 0) {
    String line = Serial.readStringUntil('\n');
    prosesPerintah(line);
  }

  if (sweep) {
    sudut += arahSweep;
    if (sudut >= 135) { sudut = 135; arahSweep = -1; Serial.println("[SWEEP] 135"); }
    if (sudut <= 45)  { sudut = 45;  arahSweep = 1;  Serial.println("[SWEEP] 45"); }
    myservo.write(sudut);
    delay(20);
  }
}
