#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""打包 App hex 并通过 CAN UDS 上传到 STM32 Bootloader。"""

import argparse
import sys
import time
from pathlib import Path

import can

# 复用同目录 pack_app.py 的打包/校验/CRC 函数
sys.path.insert(0, str(Path(__file__).resolve().parent))
from pack_app import SLOTS, read_ihex, make_bin, check_vector, crc32_iso_hdlc

REQ_ID = 0x7E0
RESP_ID = 0x7E8
DEFAULT_CHANNEL = "PCAN_USBBUS1"
DEFAULT_BITRATE = 500000
DEFAULT_TIMEOUT = 15.0
FC_TIMEOUT = 2.0


def pack_target(target: str, custom_hex=None):
    key = f"App_{target}"
    cfg = SLOTS[key]
    hex_path = Path(custom_hex) if custom_hex else cfg["hex"]
    mem = read_ihex(hex_path)
    blob, lo, hi = make_bin(mem, cfg["base"], cfg["size"])
    msp, reset = check_vector(blob, cfg["base"], cfg["size"])
    crc = crc32_iso_hdlc(blob)

    if custom_hex:
        print(f"===== {key} =====")
        print(f"hex : {hex_path} (custom)")
        print(f"bin : 不覆盖默认 releases bin（使用自定义 hex）")
    else:
        cfg["bin"].write_bytes(blob)
        print(f"===== {key} =====")
        print(f"hex : {cfg['hex']}")
        print(f"bin : {cfg['bin']}")

    print(f"start=0x{lo:08X} end=0x{hi:08X} size={len(blob)} (0x{len(blob):X})")
    print(f"MSP=0x{msp:08X} Reset_Handler=0x{reset:08X}")
    print(f"CRC32=0x{crc:08X}")
    return cfg["base"], cfg["size"], blob, crc


def send_can(bus, can_id, data):
    msg = can.Message(
        arbitration_id=can_id,
        data=bytes(data),
        is_extended_id=False,
        is_fd=False,
    )
    bus.send(msg)


def recv_can_frame(bus, can_id, deadline):
    while True:
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            return None
        msg = bus.recv(timeout=remaining)
        if msg is None:
            return None
        if (msg.arbitration_id == can_id) and (not msg.is_extended_id):
            return msg


def send_isotp_request(bus, payload: bytes):
    n = len(payload)
    if n == 0:
        raise ValueError("空 UDS 请求")
    if n <= 7:
        frame = bytes([n]) + payload + bytes(7 - n)
        send_can(bus, REQ_ID, frame)
        return
    if n > 4095:
        raise ValueError("ISO-TP 长度超过 4095")

    # First Frame
    ff = bytes([0x10 | ((n >> 8) & 0x0F), n & 0xFF]) + payload[:6]
    send_can(bus, REQ_ID, ff)

    # 等待 Flow Control
    fs = 0
    bs = 0
    stmin = 0
    while True:
        msg = recv_can_frame(bus, RESP_ID, time.monotonic() + FC_TIMEOUT)
        if msg is None or len(msg.data) < 3:
            raise TimeoutError("等待 Flow Control 超时")
        data = bytes(msg.data)
        if (data[0] >> 4) != 3:
            raise RuntimeError(f"期望 FC，收到 {data.hex(' ')}")
        fs = data[0] & 0x0F
        bs = data[1]
        stmin = data[2]
        if fs == 0:
            break
        if fs == 1:
            continue
        raise RuntimeError(f"Boot 返回 OVERFLOW(FS={fs})")

    offset = 6
    sn = 1
    block_count = 0
    while offset < n:
        chunk = payload[offset:offset + 7]
        frame = bytes([0x20 | (sn & 0x0F)]) + chunk + bytes(7 - len(chunk))
        send_can(bus, REQ_ID, frame)
        offset += len(chunk)
        sn = (sn + 1) & 0x0F
        block_count += 1

        if stmin > 0 and stmin <= 127 and offset < n:
            time.sleep(stmin / 1000.0)

        if offset < n and bs != 0 and block_count >= bs:
            while True:
                msg = recv_can_frame(bus, RESP_ID, time.monotonic() + FC_TIMEOUT)
                if msg is None or len(msg.data) < 3:
                    raise TimeoutError("等待下一帧 Flow Control 超时")
                data = bytes(msg.data)
                if (data[0] >> 4) != 3:
                    raise RuntimeError(f"期望 FC，收到 {data.hex(' ')}")
                fs = data[0] & 0x0F
                bs = data[1]
                stmin = data[2]
                if fs == 0:
                    block_count = 0
                    break
                if fs == 1:
                    continue
                raise RuntimeError(f"Boot 返回 OVERFLOW(FS={fs})")


def recv_isotp_message(bus, timeout=DEFAULT_TIMEOUT):
    deadline = time.monotonic() + timeout
    msg = recv_can_frame(bus, RESP_ID, deadline)
    if msg is None:
        raise TimeoutError("等待 Boot UDS 响应超时")

    data = bytes(msg.data)
    if len(data) < 1:
        raise RuntimeError("收到空 CAN 帧")

    pci = data[0] >> 4

    # Single Frame
    if pci == 0:
        length = data[0] & 0x0F
        if length == 0 or length > 7 or len(data) < 1 + length:
            raise RuntimeError(f"非法 SF: {data.hex(' ')}")
        return data[1:1 + length]

    # First Frame：Boot 发多帧响应时接收
    if pci == 1:
        if len(data) < 2:
            raise RuntimeError(f"非法 FF: {data.hex(' ')}")
        total = ((data[0] & 0x0F) << 8) | data[1]
        buf = bytearray(data[2:8])
        # 给 Boot 发 FC：CTS，BS=0，STmin=0
        send_can(bus, REQ_ID, bytes([0x30, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00]))
        expected_sn = 1
        while len(buf) < total:
            msg = recv_can_frame(bus, RESP_ID, deadline)
            if msg is None:
                raise TimeoutError("等待多帧响应超时")
            d = bytes(msg.data)
            if len(d) < 1 or (d[0] >> 4) != 2:
                raise RuntimeError(f"期望 CF，收到 {d.hex(' ')}")
            sn = d[0] & 0x0F
            if sn != expected_sn:
                raise RuntimeError(f"响应 CF 序号错误: 期望 {expected_sn} 收到 {sn}")
            need = min(7, total - len(buf))
            buf.extend(d[1:1 + need])
            expected_sn = (expected_sn + 1) & 0x0F
        return bytes(buf[:total])

    raise RuntimeError(f"不支持的 ISO-TP 响应帧: {data.hex(' ')}")


def uds_request(bus, payload: bytes, timeout=DEFAULT_TIMEOUT):
    print("TX UDS:", " ".join(f"{b:02X}" for b in payload))
    send_isotp_request(bus, payload)
    resp = recv_isotp_message(bus, timeout)
    print("RX UDS:", " ".join(f"{b:02X}" for b in resp))

    if len(resp) >= 3 and resp[0] == 0x7F:
        print(f"UDS 负响应: SID=0x{resp[1]:02X}, NRC=0x{resp[2]:02X}")
        raise RuntimeError("Boot 返回 UDS 负响应")
    return resp


def enforce_positive(resp: bytes, expected_sid: int, expected_sub=None):
    if len(resp) < 1 or resp[0] != expected_sid:
        raise RuntimeError(
            f"正响应 SID 不符: 期望 0x{expected_sid:02X}, 实际 {resp.hex(' ')}"
        )
    if expected_sub is not None:
        if len(resp) < 2 or resp[1] != expected_sub:
            raise RuntimeError(
                f"正响应子功能不符: 期望 0x{expected_sub:02X}, 实际 {resp.hex(' ')}"
            )


def drain_bus(bus):
    while True:
        msg = bus.recv(timeout=0.05)
        if msg is None:
            return


def main() -> int:
    parser = argparse.ArgumentParser(description="STM32 UDS OTA tool")
    parser.add_argument("--target", choices=["A", "B"], required=True,
                        help="目标下载槽（必须是非活动槽）")
    parser.add_argument("--channel", default=DEFAULT_CHANNEL)
    parser.add_argument("--bitrate", type=int, default=DEFAULT_BITRATE)
    parser.add_argument("--pack-only", action="store_true",
                        help="只打包校验，不打开 CAN")
    parser.add_argument("--no-enter-boot", action="store_true",
                        help="不发送 0x7E0 BOOT 触发帧（假设已在 Boot 升级模式）")
    parser.add_argument("--no-reset", action="store_true",
                        help="37 后不自动发 11 03 复位")
    parser.add_argument("--hex", default=None,
                        help="指定自定义 Intel HEX 文件（不覆盖默认 releases bin）")
    args = parser.parse_args()

    base, slot_capacity, blob, crc = pack_target(args.target, args.hex)
    if len(blob) == 0 or len(blob) > slot_capacity:
        raise RuntimeError("镜像长度非法")

    if args.pack_only:
        print("PACK ONLY: 不连接 CAN")
        return 0

    print(f"打开 CAN: interface=pcan channel={args.channel} bitrate={args.bitrate}")
    print("注意：运行前请关闭 PCAN-View，避免占用 PCAN 设备")

    bus = can.Bus(interface="pcan", channel=args.channel, bitrate=args.bitrate)
    try:
        if not args.no_enter_boot:
            print("发送 0x7E0 DLC=4 42 4F 4F 54，让 App_B 复位进入 Boot...")
            send_can(bus, REQ_ID, bytes([0x42, 0x4F, 0x4F, 0x54]))
            time.sleep(2.5)
        drain_bus(bus)

        resp = uds_request(bus, bytes([0x10, 0x02]))
        enforce_positive(resp, 0x50, 0x02)

        req34 = bytes([0x34, 0x00, 0x44]) + base.to_bytes(4, "big") + len(blob).to_bytes(4, "big")
        resp = uds_request(bus, req34, timeout=15.0)
        enforce_positive(resp, 0x74)
        if len(resp) < 2:
            raise RuntimeError("34 响应太短")
        lfi = resp[1]
        nbytes = (lfi >> 4) & 0x0F
        if nbytes < 1 or len(resp) < 2 + nbytes:
            raise RuntimeError(f"34 响应格式错误: {resp.hex(' ')}")
        max_block = int.from_bytes(resp[2:2 + nbytes], "big")
        if max_block == 0:
            raise RuntimeError("Boot 返回 max_block=0")
        if max_block > 256:
            max_block = 256
        print(f"Boot max_block={max_block}")

        seq = 1
        offset = 0
        total = len(blob)
        while offset < total:
            chunk = blob[offset:offset + max_block]
            req36 = bytes([0x36, seq]) + chunk
            resp = uds_request(bus, req36)
            enforce_positive(resp, 0x76)
            if len(resp) < 2 or resp[1] != seq:
                raise RuntimeError("TransferData 序号回显错误")
            offset += len(chunk)
            seq = (seq + 1) & 0xFF
            print(f"进度: {offset}/{total} ({offset * 100.0 / total:.1f}%)")

        req37 = bytes([0x37]) + crc.to_bytes(4, "big")
        resp = uds_request(bus, req37)
        enforce_positive(resp, 0x77)
        print("37 OK: Boot 已写 PENDING 元数据")

        if not args.no_reset:
            resp = uds_request(bus, bytes([0x11, 0x03]))
            enforce_positive(resp, 0x51, 0x03)
            print(f"11 03 OK: 已发送软复位，观察串口进入 TRIAL/App_{args.target}")

        time.sleep(1.0)
    finally:
        bus.shutdown()

    print("DONE")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as exc:
        print(f"ERROR: {exc}")
        raise SystemExit(1)
