# -*- coding: utf-8 -*-
"""DEPET 触摸焊盘快速检测（配合 bring-up 固件）。
用法: python E:\\depet\\host\\touch_probe.py [COM3]
把手指按在主板背面的心形 LOVE 焊盘上 1-3 秒，观察 touch_delta 是否明显上升。
"""
import re
import sys
import time

import serial

port = sys.argv[1] if len(sys.argv) > 1 else "COM3"
try:
    s = serial.Serial(port, 115200, timeout=0.2)
except Exception as e:
    print("无法打开串口", port, ":", e)
    print("确认 USB 已插好，且没有其他程序（串口监视器）占用该端口。")
    sys.exit(1)

print(f"已打开 {port} @115200")
print("请用手指按住主板【背面】的心形 LOVE 焊盘 1-3 秒，然后松开。Ctrl+C 退出。")
print("阈值 = 500；空闲基线约 0-40。\n")
try:
    last = 0
    while True:
        raw = s.readline()
        if not raw:
            continue
        line = raw.decode("utf-8", "replace").strip()
        m = re.search(r"touch_delta=(\d+).*?touched=(\d)", line)
        if not m:
            continue
        delta = int(m.group(1))
        touched = int(m.group(2))
        bar = "#" * min(46, delta // 25)
        flag = "  <== TOUCHED!" if touched else ""
        print(f"\rtouch_delta={delta:5d} |{bar:<46}| thr=500{flag}        ", end="", flush=True)
        last = delta
except KeyboardInterrupt:
    print("\n\n已退出。")
finally:
    s.close()
