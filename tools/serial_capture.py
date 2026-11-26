#!/usr/bin/env python3
"""Time-limited serial capture for the SevenChord board (needs pyserial, present in the ESP-IDF venv).

Usage: python tools/serial_capture.py COM3 60 [reset]

Never blocks forever and never fails on undecodable bytes (shown as <hex>). With "reset" it
pulses EN through RTS first so the boot log (and the reset reason) is captured from the start.
"""
import sys
import time

import serial

# Robust capture: never fails on undecodable bytes (shown as <hex>), UTF-8 safe stdout.
sys.stdout.reconfigure(encoding="utf-8", errors="replace")
port = sys.argv[1]
seconds = float(sys.argv[2])
reset = len(sys.argv) > 3 and sys.argv[3] == "reset"

ser = serial.Serial()
ser.port = port
ser.baudrate = 115200
ser.timeout = 0.5
ser.dtr = False
ser.rts = False
ser.open()
try:
    if reset:
        ser.rts = True
        time.sleep(0.1)
        ser.rts = False
    print("capture started", flush=True)
    end = time.time() + seconds
    while time.time() < end:
        raw = ser.readline()
        if not raw:
            continue
        try:
            text = raw.decode("ascii").rstrip()
        except UnicodeDecodeError:
            text = "<non-ascii %d bytes: %s>" % (len(raw), raw[:24].hex())
        print(text, flush=True)
finally:
    ser.close()
