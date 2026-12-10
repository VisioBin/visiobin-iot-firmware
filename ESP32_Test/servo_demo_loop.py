"""
Loop debug servo otomatis: KANAN dan KIRI bergantian.

Pakai:
    python servo_demo_loop.py
    python servo_demo_loop.py -p COM7 -t 60

Tiap posisi ditahan 4 detik supaya jelas terlihat.
Cocok untuk firmware utama maupun ServoDebug_FireBeetle,
karena keduanya menerima perintah KANAN, KIRI, dan STOP.
"""
import argparse
import time

import serial


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-p", "--port", default="COM7")
    ap.add_argument("-b", "--baud", type=int, default=115200)
    ap.add_argument("-t", "--seconds", type=float, default=60, help="total durasi loop")
    ap.add_argument("--tahan", type=float, default=4.0, help="durasi tiap posisi")
    args = ap.parse_args()

    try:
        ser = serial.Serial(args.port, args.baud, timeout=0.3)
    except Exception as e:
        print(f"Gagal buka {args.port}: {e}")
        print("Tutup Serial Monitor Arduino IDE atau terminal lain yang memakai port ini.")
        raise SystemExit(1)

    awal = time.time()
    print(f"Loop {args.seconds:.0f} detik di {args.port}: KANAN -> STOP -> KIRI -> STOP")
    try:
        while time.time() - awal < args.seconds:
            for cmd, tahan in (
                ("KANAN", args.tahan),
                ("STOP", 1.0),
                ("KIRI", args.tahan),
                ("STOP", 1.0),
            ):
                ser.write((cmd + "\n").encode())
                print(f"[{time.time() - awal:5.1f}s] {cmd}")
                time.sleep(tahan)
                ser.reset_input_buffer()
    except KeyboardInterrupt:
        print("\nDihentikan.")
    finally:
        ser.close()
    print("Selesai.")


if __name__ == "__main__":
    main()
