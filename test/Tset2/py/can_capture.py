#!/usr/bin/env python3
# -*- coding: utf-8 -*-
import csv
import math
import statistics
import time
from pathlib import Path

import can

DURATION_S = 20.0
TARGET_ID = 0x123
TARGET_MS = 10.0
OUT_CSV = Path(r"E:\stmf407\Project\test\Tset2\docs\can_capture_10ms_20261216.csv")


def open_bus():
    try:
        return can.Bus(interface="pcan", channel="PCAN_USBBUS1", bitrate=500000)
    except Exception as exc:
        print("PCAN_USBBUS1 open failed:", exc)
        return can.Bus(interface="pcan", channel=0, bitrate=500000)


def main():
    OUT_CSV.parent.mkdir(parents=True, exist_ok=True)
    bus = open_bus()
    rows = []
    t0 = time.perf_counter()
    idx = 0
    try:
        while (time.perf_counter() - t0) < DURATION_S:
            msg = bus.recv(timeout=0.1)
            if msg is None:
                continue
            rows.append({
                "index": idx,
                "host_time_s": f"{time.perf_counter() - t0:.6f}",
                "can_timestamp_s": f"{float(msg.timestamp):.6f}",
                "id_hex": f"0x{msg.arbitration_id:03X}",
                "dlc": msg.dlc,
                "data": msg.data.hex(" ").upper(),
            })
            idx += 1
    finally:
        bus.shutdown()

    with OUT_CSV.open("w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(
            f,
            fieldnames=["index", "host_time_s", "can_timestamp_s", "id_hex", "dlc", "data"],
        )
        writer.writeheader()
        writer.writerows(rows)

    target = [r for r in rows if r["id_hex"] == f"0x{TARGET_ID:03X}"]
    ts_can = [float(r["can_timestamp_s"]) for r in target]
    ts_host = [float(r["host_time_s"]) for r in target]

    use_can = len(ts_can) >= 2 and (max(ts_can) - min(ts_can)) > 1.0
    ts = ts_can if use_can else ts_host
    source = "PCAN hardware timestamp" if use_can else "host perf_counter"

    intervals = [(ts[i] - ts[i - 1]) * 1000.0 for i in range(1, len(ts))]
    print(f"csv: {OUT_CSV}")
    print(f"frames: total={len(rows)}, 0x123={len(target)}, "
          f"0x122={sum(1 for r in rows if r['id_hex'] == '0x122')}")
    print(f"timestamp source: {source}")

    if len(intervals) < 10:
        print("not enough 0x123 intervals")
        return

    devs = sorted(abs(v - TARGET_MS) for v in intervals)

    def pctl(p):
        k = max(1, math.ceil(p * len(devs)))
        return devs[k - 1]

    print(f"interval mean={statistics.mean(intervals):.3f} ms")
    print(f"interval min={min(intervals):.3f} ms, max={max(intervals):.3f} ms")
    print(f"interval stdev={statistics.pstdev(intervals):.3f} ms")
    print(f"abs dev P50={pctl(0.50):.3f} ms, P95={pctl(0.95):.3f} ms, "
          f"P99={pctl(0.99):.3f} ms, max={max(devs):.3f} ms")

    for th in (1.0, 2.0, 5.0):
        print(f"abs dev > {th:.1f} ms: {sum(1 for d in devs if d > th)}")


if __name__ == "__main__":
    main()