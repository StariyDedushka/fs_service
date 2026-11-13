#!/usr/bin/env python3
"""Capture a real SI-3K log + EEPROM timestamp bytes as a regression sample.

Close FS Service and the daemon first (the COM port is exclusive). Requires pyserial.

    python tools/capture_si3k.py --port COM3 --serial 001919 --out tests/data/si3k/001919_YYYY-MM-DD

The resulting folder is consumed by tests/serial/test_si3k_log_parse.cpp. Fill in
expected.json with the verified interpretation (counts/dates/values) — the test
enforces it on every build.
"""

import argparse
import datetime
import os
import time

import serial


def command(cmd, d1=0, d2=0):
    return bytes([0xF0, 0xEA, 0xE5, cmd, d1, d2, (cmd + d1 + d2) & 0xFF])


def transfer(port, payload, wait=0.8, drain=0.8, max_wait=8.0):
    port.reset_input_buffer()
    port.write(payload)
    port.flush()
    time.sleep(wait)
    data = bytearray()
    deadline = time.time() + max_wait
    last = time.time()
    while time.time() < deadline:
        chunk = port.read(port.in_waiting or 1)
        if chunk:
            data.extend(chunk)
            last = time.time()
        elif data and time.time() - last > drain:
            break
    return bytes(data)


def decode_timestamp(raw):
    r = bytearray(raw)
    r[0], r[1] = r[1], r[0]
    r[2], r[3] = r[3], r[2]
    pd = int.from_bytes(r, "little")
    return datetime.datetime(
        2000 + ((pd >> 9) & 0x7F),
        (pd >> 5) & 0x0F,
        pd & 0x1F,
        (pd >> 16) & 0x1F,
        (pd >> 21) & 0x3F,
    )


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", required=True, help="e.g. COM3")
    parser.add_argument("--baud", type=int, default=9600)
    parser.add_argument("--serial", default="unknown")
    parser.add_argument("--out", required=True)
    args = parser.parse_args()

    with serial.Serial(args.port, args.baud, timeout=0.2) as port:
        time.sleep(0.3)
        handshake = transfer(port, command(57), 0.3, 0.5, 2.0)
        print("handshake:", handshake.hex(" "))
        if handshake[:2] != b"\x03\x03":
            raise SystemExit("device did not answer 03 03; check port/protocol")

        logs = transfer(port, command(56), 1.0, 0.8, 10.0)
        print("log bytes:", len(logs))
        if not logs:
            raise SystemExit("empty log")

        ts = bytearray()
        for i in range(8):
            ts.extend(transfer(port, command(7, 0, 8 + i), 0.3, 0.5, 2.0)[:1])
        print("timestamp bytes:", ts.hex(" "))
        if len(ts) != 8:
            raise SystemExit("failed to read 8 timestamp bytes")

    start = decode_timestamp(ts[0:4])
    end = decode_timestamp(ts[4:8])
    print("device log period:", start, "-", end)

    os.makedirs(args.out, exist_ok=True)
    with open(os.path.join(args.out, "log.bin"), "wb") as f:
        f.write(logs)
    with open(os.path.join(args.out, "timestamp.bin"), "wb") as f:
        f.write(ts)
    print("saved to", args.out)
    print("Now create expected.json (records/points/dates/temp range/report rows) and "
          "run: ctest --test-dir build-windows-release -C Release -L realdata")


if __name__ == "__main__":
    main()
