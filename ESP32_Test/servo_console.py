"""
Console manual untuk servo di ESP32 / FireBeetle.

Pakai:
    python servo_console.py
    python servo_console.py -p COM7

Ketik perintah lalu Enter:
    135, 90, 45, KANAN, KIRI, TENGAH, SWEEP, HELP
    q  -> keluar
"""
import argparse
import sys
import threading

import serial


def baca(ser, stop):
    while not stop.is_set():
        try:
            line = ser.readline().decode(errors="replace").strip()
        except Exception:
            break
        if line:
            print("  " + line)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-p", "--port", default="COM7")
    ap.add_argument("-b", "--baud", type=int, default=115200)
    args = ap.parse_args()

    try:
        ser = serial.Serial(args.port, args.baud, timeout=0.5)
    except Exception as e:
        print(f"Gagal buka {args.port}: {e}")
        print("Pastikan Serial Monitor Arduino IDE / terminal lain sudah ditutup.")
        sys.exit(1)

    ser.reset_input_buffer()
    stop = threading.Event()
    threading.Thread(target=baca, args=(ser, stop), daemon=True).start()

    print(f"Terhubung ke {args.port} @ {args.baud}. Ketik HELP, q untuk keluar.\n")
    try:
        while True:
            cmd = input("> ").strip()
            if cmd.lower() in ("q", "quit", "exit"):
                break
            if not cmd:
                continue
            ser.write((cmd + "\n").encode())
    except (KeyboardInterrupt, EOFError):
        pass
    finally:
        stop.set()
        ser.close()
        print("Port ditutup.")


if __name__ == "__main__":
    main()
