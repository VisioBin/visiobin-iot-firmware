// =====================================================
//         SERVO DEBUG TOOL - ESP32 FireBeetle
// =====================================================
// Pin mapping di FireBeetle (sesuai datasheet DFR0478):
//   A4 = IO15  -> signal servo
//   Servo VCC  -> External 5V (JANGAN dari board!)
//   Servo GND  -> GND board + GND external (common)
// =====================================================

#include <ESP32Servo.h>

Servo myservo;

const int servoPin    = 15;     // A4 = IO15
const int posisiStop  = 90;
const int posisiKiri  = 60;     // kiri / organik
const int posisiKanan = 120;    // kanan / anorganik

const int durasiGerak = 1000;
const int pwmMin      = 1000;
const int pwmMax      = 2000;

bool servoAttached = false;

void printHeader() {
  Serial.println();
  Serial.println("============================================================");
  Serial.println("         SERVO DEBUG TOOL - ESP32 FireBeetle");
  Serial.println("============================================================");
  Serial.println(" Servo Signal : GPIO 15  (pin A4 di board)");
  Serial.println(" Servo VCC    : External 5V  (JANGAN dari board!)");
  Serial.println(" Servo GND    : GND board + GND power supply (common)");
  Serial.println(" PWM Range    : 1000 - 2000 us @ 50 Hz");
  Serial.println("============================================================");
  Serial.println();
}

void printCommandList() {
  Serial.println("--------------------- DAFTAR PERINTAH ---------------------");
  Serial.println(" STOP / CENTER      -> Servo ke posisi 90  (stop)");
  Serial.println(" KIRI  / LEFT       -> Servo ke posisi 60  (kiri)");
  Serial.println(" KANAN / RIGHT      -> Servo ke posisi 120 (kanan)");
  Serial.println(" FULLKIRI           -> Servo ke posisi 0");
  Serial.println(" FULLKANAN          -> Servo ke posisi 180");
  Serial.println(" ANGLE <n>          -> Servo ke sudut n (0-180)");
  Serial.println(" SWEEP              -> Sapu 0-180-0 (tes gerak halus)");
  Serial.println(" STEP               -> Gerak bertahap 0,30,60,...,180");
  Serial.println(" CONT               -> Tes servo continuous (kiri-stop-kanan)");
  Serial.println(" ATTACH / DETACH    -> Lepas/pasang PWM servo");
  Serial.println(" STATUS             -> Tampilkan status servo");
  Serial.println(" HELP               -> Tampilkan menu ini");
  Serial.println("-----------------------------------------------------------");
  Serial.println();
}

void printStatus() {
  Serial.println();
  Serial.println("+--------------------------------------------------------+");
  Serial.println("|                     SERVO STATUS                       |");
  Serial.println("+--------------------------------------------------------+");
  Serial.print  ("| Servo Pin        : GPIO ");
  Serial.println(servoPin);
  Serial.println("| Pin Fisik        : A4 (FireBeetle)");
  Serial.print  ("| Attached         : ");
  Serial.println(servoAttached ? "YES" : "NO");
  Serial.print  ("| PWM Range        : ");
  Serial.print(pwmMin); Serial.print(" - ");
  Serial.print(pwmMax); Serial.println(" us");
  Serial.print  ("| Posisi Stop      : ");
  Serial.println(posisiStop);
  Serial.print  ("| Posisi Kiri      : ");
  Serial.println(posisiKiri);
  Serial.print  ("| Posisi Kanan     : ");
  Serial.println(posisiKanan);
  Serial.print  ("| Free Heap        : ");
  Serial.print(ESP.getFreeHeap());
  Serial.println(" bytes");
  Serial.println("+--------------------------------------------------------+");
  Serial.println();
}

void attachServo() {
  if (servoAttached) {
    Serial.println("[INFO] Servo sudah attach.");
    return;
  }
  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  ESP32PWM::allocateTimer(2);
  ESP32PWM::allocateTimer(3);

  myservo.setPeriodHertz(50);
  int ch = myservo.attach(servoPin, pwmMin, pwmMax);

  if (ch < 0) {
    Serial.println("[ERROR] Gagal attach servo! Cek pin/wiring.");
    servoAttached = false;
    return;
  }
  servoAttached = true;
  Serial.print("[OK] Servo attached, PWM channel = ");
  Serial.println(ch);
}

void moveTo(int angle, const char *label = nullptr) {
  if (!servoAttached) attachServo();
  if (!servoAttached) return;

  if (angle < 0)   angle = 0;
  if (angle > 180) angle = 180;

  Serial.print("[MOVE] Servo -> ");
  Serial.print(angle);
  if (label) {
    Serial.print("  (");
    Serial.print(label);
    Serial.print(")");
  }
  Serial.println();

  myservo.write(angle);
  delay(durasiGerak);

  Serial.println("[OK] Gerakan selesai");
  Serial.println();
}

void sweepTest() {
  if (!servoAttached) attachServo();
  Serial.println("[TEST] SWEEP 0 -> 180 -> 0");
  for (int a = 0; a <= 180; a += 10) {
    myservo.write(a);
    Serial.print("  Angle: "); Serial.println(a);
    delay(150);
  }
  for (int a = 180; a >= 0; a -= 10) {
    myservo.write(a);
    Serial.print("  Angle: "); Serial.println(a);
    delay(150);
  }
  myservo.write(posisiStop);
  Serial.println("[OK] SWEEP selesai, kembali ke 90");
  Serial.println();
}

void stepTest() {
  if (!servoAttached) attachServo();
  Serial.println("[TEST] STEP 0,30,60,90,120,150,180");
  int steps[] = {0, 30, 60, 90, 120, 150, 180, 90};
  for (int i = 0; i < 8; i++) {
    Serial.print("  Step -> "); Serial.println(steps[i]);
    myservo.write(steps[i]);
    delay(700);
  }
  Serial.println("[OK] STEP selesai");
  Serial.println();
}

void continuousTest() {
  if (!servoAttached) attachServo();
  Serial.println("[TEST] CONTINUOUS");

  Serial.println("  -> Stop (90)");
  myservo.write(posisiStop);   delay(800);
  Serial.println("  -> Kiri (60)");
  myservo.write(posisiKiri);   delay(1500);
  Serial.println("  -> Stop (90)");
  myservo.write(posisiStop);   delay(500);
  Serial.println("  -> Kanan (120)");
  myservo.write(posisiKanan);  delay(1500);
  Serial.println("  -> Stop (90)");
  myservo.write(posisiStop);   delay(500);

  Serial.println("[OK] CONTINUOUS selesai");
  Serial.println();
}

void setup() {
  Serial.begin(115200);
  delay(2000);

  printHeader();

  Serial.println("[SETUP] Meng-attach servo...");
  attachServo();

  Serial.println("[SETUP] Posisi awal -> STOP (90)");
  myservo.write(posisiStop);
  delay(1000);

  Serial.println("[OK] Servo siap");
  Serial.println();
  printCommandList();
  printStatus();
}

void loop() {
  if (Serial.available() > 0) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd.length() == 0) return;

    String u = cmd;
    u.toUpperCase();

    if (u == "STOP" || u == "CENTER") {
      moveTo(posisiStop, "stop");
    }
    else if (u == "KIRI" || u == "LEFT") {
      moveTo(posisiKiri, "kiri");
    }
    else if (u == "KANAN" || u == "RIGHT") {
      moveTo(posisiKanan, "kanan");
    }
    else if (u == "FULLKIRI") {
      moveTo(0, "full kiri");
    }
    else if (u == "FULLKANAN") {
      moveTo(180, "full kanan");
    }
    else if (u == "SWEEP") {
      sweepTest();
    }
    else if (u == "STEP") {
      stepTest();
    }
    else if (u == "CONT") {
      continuousTest();
    }
    else if (u == "ATTACH") {
      attachServo();
    }
    else if (u == "DETACH") {
      if (servoAttached) {
        myservo.detach();
        servoAttached = false;
        Serial.println("[OK] Servo detached (PWM mati)");
      } else {
        Serial.println("[INFO] Servo belum attach.");
      }
    }
    else if (u == "STATUS") {
      printStatus();
    }
    else if (u == "HELP") {
      printCommandList();
    }
    else if (u.startsWith("ANGLE")) {
      int sp = u.indexOf(' ');
      if (sp < 0) {
        Serial.println("[ERROR] Format: ANGLE <0-180>");
      } else {
        int a = cmd.substring(sp + 1).toInt();
        if (a >= 0 && a <= 180) moveTo(a, "custom");
        else Serial.println("[ERROR] Angle harus 0-180");
      }
    }
    else {
      Serial.print("[WARNING] Perintah tidak dikenal: ");
      Serial.println(cmd);
      Serial.println("[INFO] Ketik HELP untuk daftar perintah.");
    }

    while (Serial.available() > 0) Serial.read();
  }
}
