#!/usr/bin/env python3
# -*- coding: utf-8 -*-

import argparse
import os
import re
import sys
import time

try:
    import serial
except ImportError:
    print("缺少 pyserial，请执行：py -3 -m pip install pyserial")
    sys.exit(1)


def crc16_ccitt_false(data: bytes) -> int:
    crc = 0xFFFF
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc


HEAD = b"\xAA\x55"

def build_frame(seq: int, cmd: int = 0x01, data: bytes = b"") -> bytes:
    body = bytes([1 + 1 + len(data), cmd, seq & 0xFF]) + data
    crc = crc16_ccitt_false(body)
    return HEAD + body + bytes([crc >> 8, crc & 0xFF])

def make_data(seq: int) -> bytes:
    return bytes([seq & 0xFF, (~seq) & 0xFF, 0x55, 0xAA])

def build_frames(count: int) -> list[bytes]:
    frames = []
    for i in range(count):
        seq = i & 0xFF
        frames.append(build_frame(seq, 0x01, make_data(seq)))
    return frames

def send_frames(ser, frames, args):
    total = len(frames)
    batch = args.batch
    buf = bytearray()
    bad_left = args.bad_crc
    bad_step = max(1, total // max(1, bad_left)) if bad_left > 0 else 0

    for i, frame in enumerate(frames):
        if bad_left > 0 and i % bad_step == 0:
            bad = bytearray(frame)
            bad[-1] ^= 0xFF
            ser.write(bad)
            bad_left -= 1

        if args.split:
            ser.write(frame[:5])
            time.sleep(args.split_delay)
            ser.write(frame[5:])
        else:
            buf += frame
            if len(buf) >= batch * len(frame):
                ser.write(buf)
                buf.clear()

        if args.noise > 0 and i % args.noise == 0:
            ser.write(b"\x00\xFF\x12\x34\x56\x78")

        if (i + 1) % 1000 == 0:
            print(f"\r已发送 {i + 1}/{total}", end="", flush=True)

    if buf:
        ser.write(buf)
    ser.flush()
    print()

def read_summaries(ser, wait_s):
    deadline = time.time() + wait_s
    line_buf = ""
    summary = {}

    while time.time() < deadline:
        data = ser.read(ser.in_waiting or 1)
        if not data:
            continue
        line_buf += data.decode("utf-8", errors="replace")
        while "\n" in line_buf:
            line, line_buf = line_buf.split("\n", 1)
            line = line.strip()
            if not line:
                continue
            print("[BOARD]", line)

            pairs = dict(re.findall(r"(\w+)=(\d+)", line))
            if "good" in pairs:
                summary.update(pairs)

    return summary

def check(summary, args):
    frames = args.frames
    bad = args.bad_crc

    expected = {
        "good": frames,
        "app": frames,
        "crc": bad,
        "len": 0,
        "seqerr": 0,
        "drop": 0,
    }

    ok = True
    for key, exp in expected.items():
        got = int(summary.get(key, -1))
        status = "OK" if got == exp else "FAIL"
        if got != exp:
            ok = False
        print(f"{key:7s}: 期望 {exp:6d}  实际 {got:6d}  {status}")

    return ok


def parse_args():
    p = argparse.ArgumentParser()
    p.add_argument("--port", required=True)
    p.add_argument("--baud", type=int, default=115200)
    p.add_argument("--frames", type=int, default=10000)
    p.add_argument("--bad-crc", type=int, default=0)
    p.add_argument("--split", action="store_true")
    p.add_argument("--split-delay", type=float, default=0.001)
    p.add_argument("--batch", type=int, default=32)
    p.add_argument("--noise", type=int, default=0,
                   help="每 N 帧插入一段噪声，0 表示不插")
    p.add_argument("--wait", type=float, default=6.0,
                   help="发送后继续接收多少秒")
    return p.parse_args()


def main():
    args = parse_args()

    frames = build_frames(args.frames)

    ser = serial.Serial(
        port=args.port,
        baudrate=args.baud,
        bytesize=8,
        parity=serial.PARITY_NONE,
        stopbits=serial.STOPBITS_ONE,
        timeout=0.1,
        write_timeout=30,
    )

    print(f"发送 {args.frames} 帧, 坏帧 {args.bad_crc}, "
          f"split={args.split}, batch={args.batch}, noise={args.noise}")

    send_frames(ser, frames, args)
    print("发送完成，等待板子汇总...")
    summary = read_summaries(ser, args.wait)
    ser.close()

    if not summary:
        print("没有收到板子汇总，检查串口/固件/是否复位")
        return 1

    ok = check(summary, args)
    print("结果:", "PASS" if ok else "FAIL")
    return 0 if ok else 1

if __name__ == "__main__":
    sys.exit(main())

