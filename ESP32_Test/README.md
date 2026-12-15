# ESP32 Test — VisioBin

Aset bench yang **benar-benar ada** di folder ini. Firmware produksi ada di
[`../ESP32_Firmware/`](../ESP32_Firmware/ESP32_Firmware.ino) — tes komponen
load cell dan MQ-137 dilakukan lewat firmware utama (telemetri serial +
perintah `STATUS`/`TARE`/`CAL1`/`CAL2`), tidak ada sketch terpisah untuknya.

## Isi folder

| Aset | Fungsi |
|---|---|
| `Test_Servo/Test_Servo.ino` | Tes servo manual positional: posisi ditahan, perintah angka 0–180 / `KANAN` (120°) / `KIRI` (60°) / `TENGAH` (90°) / `SWEEP` 45↔135. Untuk cek arah flap sebelum firmware utama dipakai. |
| `ServoDebug_FireBeetle/ServoDebug_FireBeetle.ino` | Debug PWM servo khusus board FireBeetle, termasuk pola cek `attach()` yang benar (channel < 0 = gagal). |
| `Test_Servo_Lama/Test_Servo_Lama.ino` | Sketch lama (referensi sudut positional 45°/135°). Jangan dipakai untuk produksi. |
| `servo_console.py` | Konsol serial interaktif ke ESP32 untuk kirim perintah manual. |
| `servo_demo_loop.py` | Demo loop serial untuk `Test_Servo`. |

> Folder `../backup/` berisi firmware lama dengan pin dan mapping arah
> servo yang berbeda — **jangan di-flash ke unit produksi**.

## Wiring firmware utama (ESP32_Firmware)

| Komponen | Pin ESP32 |
|---|---|
| Servo MG996R (signal) | GPIO 13 |
| MQ-137 A0 | GPIO 34 (maks 3.3V — pasang pembagi tegangan bila AO 5V) |
| HX711 #1 (anorganik) | DT GPIO 25, SCK GPIO 32 |
| HX711 #2 (organik) | DT GPIO 26, SCK GPIO 33 |

Servo MG996R positional: organik → 135°, anorganik → 45°, tengah 90°.
Supply servo dari adaptor 5V terpisah (arus stall tinggi) dengan ground
bersama ke ESP32. MQ-137 heater wajib 5V. VL53L0X/TCA9548A **tidak
dipakai lagi** — jarak dihitung dari berat di edge node.

## Library yang dibutuhkan firmware utama

- `ESP32Servo` (Kevin Harrington)
- `HX711` (Bogdan Necula)

Firmware utama tidak memakai ArduinoJson (JSON telemetri dibangun manual).

## Urutan bench yang disarankan

1. **Servo:** flash `Test_Servo`, jalankan `SWEEP`. Pastikan 135° adalah
   sisi organik dan 45° sisi anorganik pada mekanik aslimu; bila terbalik,
   tukar konstanta `servoKanan`/`servoKiri` di firmware utama.
2. **Load cell:** flash firmware utama, kosongkan kedua platform, kirim
   `TARE`. Letakkan beban yang beratnya diketahui, catat gram di snapshot
   serial. Sesuaikan faktor dengan `CAL1 <faktor>` / `CAL2 <faktor>`
   (sementara sampai reboot), lalu permanenkan nilai yang benar di
   `calibration_factor_1/2` pada kode.
3. **MQ-137:** beri daya, tunggu warmup 60 detik (telemetri gas bernilai
   `null` selama itu), lalu nilai tegangan yang terbaca masuk akal
   terhadap konsentrasi amonia di sekitar sensor.
