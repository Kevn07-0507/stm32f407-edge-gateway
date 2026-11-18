#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
串口调试器 / 自动发送脚本（STM32 / CH340 等通用）

依赖：
    py -3 -m pip install pyserial

常用示例：
    # 列出所有串口
    py -3 uart_debugger.py --list

    # 发 10240 字节，0x00~0xFF 循环
    py -3 uart_debugger.py --port COM5 --baud 115200 --count 10240 --pattern inc

    # 发一个原始字节 0x55（不是文本 "55"）
    py -3 uart_debugger.py --port COM5 --pattern fixed --value 0x55 --count 1

    # 发文本 "55"（实际是两个字节 0x35 0x35，用来对比）
    py -3 uart_debugger.py --port COM5 --pattern text --text "55" --count 2

    # 发送后持续接收，直到 Ctrl+C
    py -3 uart_debugger.py --port COM5 --count 10240 --pattern inc --save rx.bin

    # 只接收，不发送，持续运行直到 Ctrl+C
    py -3 uart_debugger.py --port COM5 --listen

    # 校验位测试（板子必须配置相同的校验）
    py -3 uart_debugger.py --port COM5 --parity E --count 16

    # 每 256 字节停 10ms
    py -3 uart_debugger.py --port COM5 --count 10240 --chunk 256 --interval 0.01

说明：
    --pattern inc     0x00,0x01,...,0xFF 循环
    --pattern zero    全 0x00
    --pattern random  随机字节
    --pattern fixed   固定字节（--value）
    --pattern text    文本（--text）
    --pattern hex     十六进制串（--hex-string "55 AA 01"）
    --pattern file    文件内容（--file path）

注意：
    默认发送完成后会一直接收，按 Ctrl+C 退出。
    如需 N 秒后自动退出，加 --wait N（或 --exit-after N）。
    串口的“文本 55”和“十六进制 0x55”不是一回事：
    文本 "55" -> 0x35 0x35
    十六进制 55 -> 0x55
"""

import argparse
import os
import sys
import threading
import time

try:
    import serial
    from serial.tools import list_ports
except ImportError:
    print("缺少 pyserial，请先执行：")
    print("    py -3 -m pip install pyserial")
    sys.exit(1)


PARITY_MAP = {
    "N": serial.PARITY_NONE,
    "E": serial.PARITY_EVEN,
    "O": serial.PARITY_ODD,
    "M": serial.PARITY_MARK,
    "S": serial.PARITY_SPACE,
}

STOPBITS_MAP = {
    "1": serial.STOPBITS_ONE,
    "1.5": serial.STOPBITS_ONE_POINT_FIVE,
    "2": serial.STOPBITS_TWO,
}


class Stats:
    """线程间共享的统计信息。"""

    def __init__(self):
        self.lock = threading.Lock()
        self.sent = 0
        self.rx = 0
        self.start = time.time()

    def add_sent(self, n):
        with self.lock:
            self.sent += n

    def add_rx(self, n):
        with self.lock:
            self.rx += n

    def snapshot(self):
        with self.lock:
            return self.sent, self.rx, time.time() - self.start


class SerialReader(threading.Thread):
    """后台接收线程：读串口并打印/保存。"""

    def __init__(self, ser, stop_event, stats, save_path=None, quiet=False,
                 show_hex=False):
        super().__init__(daemon=True)
        self.ser = ser
        self.stop_event = stop_event
        self.stats = stats
        self.save_path = save_path
        self.quiet = quiet
        self.show_hex = show_hex
        self._line_buf = ""

    def _print_rx(self, data):
        if self.quiet:
            return

        if self.show_hex:
            print("[RX] " + data.hex(" "))
            return

        text = data.decode("utf-8", errors="replace")
        self._line_buf += text
        while "\n" in self._line_buf:
            line, self._line_buf = self._line_buf.split("\n", 1)
            print("[RX] " + line.rstrip("\r"))

    def flush_partial(self):
        """退出前把没有换行的最后一行打印出来。"""
        if self.quiet or self.show_hex:
            return
        if self._line_buf:
            print("[RX] " + self._line_buf.rstrip("\r"))
            self._line_buf = ""

    def run(self):
        f = None
        if self.save_path:
            try:
                f = open(self.save_path, "wb")
            except OSError as e:
                print(f"[警告] 无法保存接收数据：{e}")
                f = None

        try:
            while not self.stop_event.is_set():
                try:
                    n = self.ser.in_waiting
                    data = self.ser.read(n if n > 0 else 1)
                except Exception as e:
                    if not self.stop_event.is_set():
                        print(f"\n[RX 错误] {e}")
                    break

                if data:
                    self.stats.add_rx(len(data))
                    if f:
                        f.write(data)
                        f.flush()
                    self._print_rx(data)
        finally:
            if f:
                f.close()


def list_serial_ports():
    ports = list(list_ports.comports())
    if not ports:
        print("没有找到串口。请检查 USB 转串口 / CH340 驱动。")
        return []

    print("可用串口：")
    for p in ports:
        print(f"    {p.device:10s}  {p.description}")
    return [p.device for p in ports]


def build_payload(args):
    """根据 --pattern 生成要发送的数据。"""

    if args.pattern == "inc":
        count = args.count if args.count is not None else 10240
        base = bytes(range(256))
        return (base * (count // 256 + 1))[:count]

    if args.pattern == "zero":
        count = args.count if args.count is not None else 10240
        return b"\x00" * count

    if args.pattern == "random":
        count = args.count if args.count is not None else 10240
        return os.urandom(count)

    if args.pattern == "fixed":
        count = args.count if args.count is not None else 10240
        return bytes([args.value & 0xFF]) * count

    if args.pattern == "text":
        data = args.text.encode("utf-8")
        if not data:
            raise ValueError("--text 不能为空")
        count = args.count if args.count is not None else len(data)
        return (data * (count // len(data) + 1))[:count]

    if args.pattern == "hex":
        s = args.hex_string.replace(",", " ")
        s = s.replace("0x", " ").replace("0X", " ")
        data = bytes.fromhex(s)
        if not data:
            raise ValueError("--hex-string 解析为空，例如：--hex-string \"55 AA 01\"")
        count = args.count if args.count is not None else len(data)
        return (data * (count // len(data) + 1))[:count]

    if args.pattern == "file":
        if not args.file:
            raise ValueError("--pattern file 需要同时指定 --file")
        with open(args.file, "rb") as f:
            data = f.read()
        if not data:
            raise ValueError("文件为空")
        count = args.count if args.count is not None else len(data)
        return (data * (count // len(data) + 1))[:count]

    raise ValueError(f"未知 pattern: {args.pattern}")


def send_payload(ser, payload, args, stats):
    """按 chunk 发送，支持 interval 和 repeat。"""

    chunk = max(1, args.chunk)
    total = len(payload) * args.repeat
    last_progress = time.time()

    try:
        for r in range(args.repeat):
            for i in range(0, len(payload), chunk):
                block = payload[i:i + chunk]
                ser.write(block)
                stats.add_sent(len(block))

                if args.interval > 0:
                    time.sleep(args.interval)

                if args.progress > 0:
                    now = time.time()
                    if now - last_progress >= args.progress:
                        sent, _, elapsed = stats.snapshot()
                        speed = sent / elapsed if elapsed > 0 else 0
                        print(
                            f"\r发送 {sent}/{total} "
                            f"({sent * 100.0 / total:.1f}%) "
                            f"速度 {speed:.0f} B/s",
                            end="",
                            flush=True,
                        )
                        last_progress = now

        ser.flush()
        if args.progress > 0:
            print()
    except KeyboardInterrupt:
        print("\n[发送] 用户中断")
        raise


def positive_int(s):
    v = int(s, 0)
    if v <= 0:
        raise argparse.ArgumentTypeError("必须是正整数")
    return v


def parse_args():
    p = argparse.ArgumentParser(
        description="串口调试器：自动发送大量数据，支持校验位/停止位/接收保存",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=__doc__,
    )

    p.add_argument("--list", action="store_true", help="列出所有串口后退出")
    p.add_argument("-p", "--port", help="串口号，例如 COM5")
    p.add_argument("-b", "--baud", type=positive_int, default=115200,
                   help="波特率，默认 115200")
    p.add_argument("--bytesize", type=int, choices=[5, 6, 7, 8], default=8,
                   help="数据位，默认 8")
    p.add_argument("--parity", choices=list(PARITY_MAP.keys()), default="N",
                   help="校验：N=None, E=Even, O=Odd, M=Mark, S=Space")
    p.add_argument("--stopbits", choices=list(STOPBITS_MAP.keys()), default="1",
                   help="停止位：1 / 1.5 / 2")
    p.add_argument("--timeout", type=float, default=0.1,
                   help="读超时（秒），默认 0.1")

    p.add_argument("-n", "--count", type=positive_int, default=None,
                   help="发送总字节数；inc/zero/random/fixed 默认 10240")
    p.add_argument("--pattern",
                   choices=["inc", "zero", "random", "fixed", "text", "hex", "file"],
                   default="inc", help="发送内容类型")
    p.add_argument("--value", type=lambda s: int(s, 0), default=0x55,
                   help="--pattern fixed 的字节，默认 0x55")
    p.add_argument("--text", default="55",
                   help="--pattern text 的文本，默认 \"55\"")
    p.add_argument("--hex-string", default="55 AA",
                   help="--pattern hex 的十六进制串，默认 \"55 AA\"")
    p.add_argument("--file", help="--pattern file 的文件路径")

    p.add_argument("--chunk", type=positive_int, default=256,
                   help="每次 write 的字节数，默认 256")
    p.add_argument("--interval", type=float, default=0.0,
                   help="每个 chunk 之间等待秒数，默认 0")
    p.add_argument("--repeat", type=positive_int, default=1,
                   help="重复发送次数，默认 1")

    p.add_argument("--save", help="把接收到的数据保存到文件")
    p.add_argument("--no-reader", action="store_true", help="不启动接收线程")
    p.add_argument("--listen", "--no-send", action="store_true",
                   help="只接收，不发送；持续运行直到 Ctrl+C")
    p.add_argument("--quiet", action="store_true", help="不打印接收内容")
    p.add_argument("--hex", action="store_true", help="接收内容用 HEX 显示")
    p.add_argument("--progress", type=float, default=0.5,
                   help="发送进度打印间隔（秒），0 表示不打印")
    p.add_argument("--wait", "--exit-after", dest="wait", type=float, default=0.0,
                   help="发送后继续接收 N 秒再退出；0=一直运行（默认），Ctrl+C 退出")

    return p.parse_args()


def main():
    args = parse_args()

    if args.list:
        list_serial_ports()
        return 0

    if not args.port:
        ports = list_serial_ports()
        if not ports:
            return 1
        try:
            args.port = input("请输入串口号（例如 COM5）：").strip()
        except EOFError:
            return 1
        if not args.port:
            return 1

    if args.listen and args.no_reader:
        print("[参数错误] --listen 需要接收线程，不能和 --no-reader 一起使用")
        return 1

    if args.listen:
        payload = b""
        total = 0
    else:
        try:
            payload = build_payload(args)
        except Exception as e:
            print(f"[参数错误] {e}")
            return 1
        total = len(payload) * args.repeat

    mode_desc = "只接收（不发送）" if args.listen else args.pattern
    send_desc = "0（只接收）" if args.listen else f"{total} 字节 × {args.repeat} 次"

    print("=" * 60)
    print(f"串口      : {args.port}")
    print(f"波特率    : {args.baud}")
    print(f"格式      : {args.bytesize} 数据位, 校验 {args.parity}, "
          f"{args.stopbits} 停止位")
    print(f"发送内容  : {mode_desc}")
    print(f"发送总数  : {send_desc}")
    print(f"chunk     : {args.chunk} 字节, interval={args.interval}s")
    print("=" * 60)

    try:
        ser = serial.Serial(
            port=args.port,
            baudrate=args.baud,
            bytesize=args.bytesize,
            parity=PARITY_MAP[args.parity],
            stopbits=STOPBITS_MAP[args.stopbits],
            timeout=args.timeout,
            write_timeout=2.0,
        )
    except serial.SerialException as e:
        print(f"[打开串口失败] {e}")
        print("请检查：串口号是否正确、CH340 驱动、是否被其他软件占用。")
        return 1

    stats = Stats()
    stop_event = threading.Event()
    reader = None

    if not args.no_reader:
        reader = SerialReader(
            ser=ser,
            stop_event=stop_event,
            stats=stats,
            save_path=args.save,
            quiet=args.quiet,
            show_hex=args.hex,
        )
        reader.start()

    try:
        if not args.listen:
            send_payload(ser, payload, args, stats)
            print("发送完成。")

        if not args.no_reader:
            if args.wait > 0:
                print(f"继续接收 {args.wait:.1f}s 后自动退出 ...")
                time.sleep(args.wait)
            else:
                print("持续接收中，按 Ctrl+C 退出 ...")
                while True:
                    time.sleep(0.2)
    except KeyboardInterrupt:
        print("\n用户中断，关闭串口 ...")
    finally:
        stop_event.set()
        try:
            if reader:
                reader.join(timeout=1.0)
                reader.flush_partial()
        except Exception:
            pass
        try:
            ser.close()
        except Exception:
            pass

    sent, rx, elapsed = stats.snapshot()
    print("-" * 60)
    print(f"已发送 : {sent} 字节")
    print(f"已接收 : {rx} 字节")
    print(f"耗时   : {elapsed:.3f} s")
    if elapsed > 0:
        print(f"发送速度: {sent / elapsed:.0f} B/s")
    if args.save:
        print(f"接收数据已保存到: {args.save}")
    print("完成")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as e:
        print(f"[未处理异常] {e}")
        sys.exit(1)
