#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""把 Keil 生成的 App_A / App_B hex 打包成 bin，并检查向量表、槽范围、CRC32。"""

from pathlib import Path

MDK_OUT = Path(r"E:\stmf407\Project\test\Tset2\MDK-ARM\Tset2")
OUT_DIR = Path(r"E:\stmf407\releases\app_slots_20261218")

SRAM_BASE = 0x20000000
SRAM_TOP = 0x20020000  # STM32F407ZGT6 主 SRAM 128KB 的末尾（不含）

SLOTS = {
    "App_A": {
        "hex": MDK_OUT / "Tset2_AppA.hex",
        "bin": OUT_DIR / "app_a.bin",
        "base": 0x08020000,
        "size": 0x00020000,  # 128 KB
    },
    "App_B": {
        "hex": MDK_OUT / "Tset2_AppB.hex",
        "bin": OUT_DIR / "app_b.bin",
        "base": 0x08040000,
        "size": 0x00020000,  # 128 KB
    },
}


def read_ihex(path: Path) -> dict[int, int]:
    """读 Intel HEX，返回 {绝对地址: 字节值}。"""
    if not path.exists():
        raise FileNotFoundError(str(path))

    mem: dict[int, int] = {}
    upper = 0
    eof = False

    for lineno, raw in enumerate(path.read_text(encoding="ascii", errors="ignore").splitlines(), 1):
        line = raw.strip()
        if not line:
            continue
        if not line.startswith(":"):
            raise ValueError(f"{path.name}:{lineno} 不是 Intel HEX 行")

        data = bytes.fromhex(line[1:])
        if len(data) < 5:
            raise ValueError(f"{path.name}:{lineno} 记录太短")

        count = data[0]
        if len(data) != count + 5:
            raise ValueError(f"{path.name}:{lineno} 长度字段不符")

        addr = (data[1] << 8) | data[2]
        rtype = data[3]
        payload = data[4:4 + count]
        checksum = data[4 + count]

        if (sum(data[:-1]) + checksum) & 0xFF != 0:
            raise ValueError(f"{path.name}:{lineno} 校验和错误")

        if rtype == 0x00:
            full = upper + addr
            for i, b in enumerate(payload):
                mem[full + i] = b
        elif rtype == 0x01:
            eof = True
            break
        elif rtype == 0x02:
            if len(payload) != 2:
                raise ValueError(f"{path.name}:{lineno} type 02 长度错误")
            upper = int.from_bytes(payload, "big") << 4
        elif rtype == 0x04:
            if len(payload) != 2:
                raise ValueError(f"{path.name}:{lineno} type 04 长度错误")
            upper = int.from_bytes(payload, "big") << 16
        elif rtype in (0x03, 0x05):
            pass
        else:
            raise ValueError(f"{path.name}:{lineno} 不支持的类型 0x{rtype:02X}")

    if not eof:
        raise ValueError(f"{path.name} 缺少 EOF 记录")
    if not mem:
        raise ValueError(f"{path.name} 没有数据")

    return mem


def make_bin(mem: dict[int, int], base: int, size: int) -> tuple[bytes, int, int]:
    lo = min(mem.keys())
    hi = max(mem.keys())

    if lo != base:
        raise ValueError(f"起始地址 0x{lo:08X} != 槽起始 0x{base:08X}")
    if hi >= base + size:
        raise ValueError(
            f"结束地址 0x{hi:08X} 超出槽末尾 0x{base + size - 1:08X}"
        )

    blob = bytearray(b"\xFF") * (hi - base + 1)
    for addr, value in mem.items():
        blob[addr - base] = value
    return bytes(blob), lo, hi


def crc32_iso_hdlc(data: bytes) -> int:
    """标准 CRC-32（与 zlib.crc32 相同，poly=0xEDB88320 反射）。"""
    crc = 0xFFFFFFFF
    for b in data:
        crc ^= b
        for _ in range(8):
            if crc & 1:
                crc = (crc >> 1) ^ 0xEDB88320
            else:
                crc >>= 1
    return crc ^ 0xFFFFFFFF


def check_vector(blob: bytes, base: int, size: int) -> tuple[int, int]:
    if len(blob) < 8:
        raise ValueError("镜像长度不足 8 字节，无法读取向量表")

    msp = int.from_bytes(blob[0:4], "little")
    reset = int.from_bytes(blob[4:8], "little")

    if not (SRAM_BASE < msp <= SRAM_TOP):
        raise ValueError(f"MSP=0x{msp:08X} 不在 SRAM 范围")
    if (msp & 0x7) != 0:
        raise ValueError(f"MSP=0x{msp:08X} 未 8 字节对齐")
    if (reset & 1) == 0:
        raise ValueError(f"Reset_Handler=0x{reset:08X} 没有 Thumb 位")
    if not (base <= reset < base + size):
        raise ValueError(
            f"Reset_Handler=0x{reset:08X} 不在槽 [0x{base:08X}, 0x{base + size:08X})"
        )

    return msp, reset


def main() -> int:
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    ok = True

    for name, cfg in SLOTS.items():
        try:
            mem = read_ihex(cfg["hex"])
            blob, lo, hi = make_bin(mem, cfg["base"], cfg["size"])
            msp, reset = check_vector(blob, cfg["base"], cfg["size"])
            crc = crc32_iso_hdlc(blob)
            cfg["bin"].write_bytes(blob)

            print(f"===== {name} =====")
            print(f"hex : {cfg['hex']}")
            print(f"bin : {cfg['bin']}")
            print(f"start=0x{lo:08X} end=0x{hi:08X} size={len(blob)} (0x{len(blob):X})")
            print(f"MSP=0x{msp:08X} Reset_Handler=0x{reset:08X}")
            print(f"CRC32=0x{crc:08X}")
            print("RESULT: PASS")
        except Exception as exc:
            ok = False
            print(f"===== {name} =====")
            print(f"RESULT: FAIL: {exc}")

    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())