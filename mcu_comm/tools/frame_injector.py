#!/usr/bin/env python3
"""协议帧注入工具：向 STM32 USB CDC 发送合法/错误 CRC 帧。"""

from __future__ import annotations

import argparse
import os
import subprocess
import sys
import time
from pathlib import Path
from typing import List, Sequence, Set

import frame_tools


def _parse_directions(value: str) -> Set[str]:
  return {x.strip() for x in value.split(",") if x.strip()}


def _parse_mode(value: str) -> str:
  valid = {"valid", "badcrc", "both"}
  if value not in valid:
    raise argparse.ArgumentTypeError(f"mode must be one of: {', '.join(sorted(valid))}")
  return value


def _configure_serial_port(port: str, baudrate: int) -> None:
  cmd = [
      "stty",
      "-F",
      port,
      str(baudrate),
      "cs8",
      "-cstopb",
      "-parenb",
      "raw",
      "-echo",
      "-icanon",
      "min",
      "0",
      "time",
      "1",
  ]
  subprocess.run(cmd, check=True)


def _send_frames_raw(
    port: str,
    baudrate: int,
    frames: Sequence[bytes],
    interval_ms: int,
    read_back_ms: int,
) -> int:
  _configure_serial_port(port, baudrate)
  fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_SYNC)
  sent = 0
  try:
    for frame in frames:
      os.write(fd, frame)
      sent += 1
      if read_back_ms > 0:
        time.sleep(read_back_ms / 1000.0)
        try:
          data = os.read(fd, 4096)
          if data:
            print(f"[RX] {frame_tools.bytes_to_hex(data)}")
        except OSError:
          pass
      if interval_ms > 0:
        time.sleep(interval_ms / 1000.0)
  finally:
    os.close(fd)
  return sent


def main() -> int:
  parser = argparse.ArgumentParser(description="mcu_comm 协议帧注入工具")
  parser.add_argument(
      "--protocol",
      default=str(Path(__file__).resolve().parents[1] / "protocol_generator" / "protocol_definition.json"),
      help="protocol_definition.json 路径",
  )
  parser.add_argument("--port", default="/dev/ttyACM1", help="串口设备")
  parser.add_argument("--baudrate", type=int, default=115200, help="串口波特率")
  parser.add_argument(
      "--directions",
      default="pc_to_mcu,bidirectional",
      help="参与注入方向，逗号分隔",
  )
  parser.add_argument("--mode", type=_parse_mode, default="both", help="注入模式: valid/badcrc/both")
  parser.add_argument("--repeat", type=int, default=1, help="每个帧发送重复次数")
  parser.add_argument("--interval-ms", type=int, default=100, help="帧间隔(ms)")
  parser.add_argument("--read-back-ms", type=int, default=0, help="发送后读取延时(ms)")
  parser.add_argument("--mid", default=None, help="覆盖 MID（例如 0x05）")
  parser.add_argument("--dry-run", action="store_true", help="仅打印帧，不实际发送")
  args = parser.parse_args()

  protocol = frame_tools.load_protocol(Path(args.protocol).resolve())
  directions = _parse_directions(args.directions)
  packets = frame_tools.select_packets(protocol, directions)
  if not packets:
    print("[TX] 未匹配到数据包，请检查 --directions。")
    return 1

  mid_override = frame_tools.parse_int(args.mid) if args.mid else None
  built = frame_tools.build_frames_for_packets(protocol, packets, mid_override=mid_override)

  frames_to_send: List[bytes] = []
  for item in built:
    selected: List[bytes] = []
    if args.mode in {"valid", "both"}:
      selected.append(item.frame_valid)
    if args.mode in {"badcrc", "both"}:
      selected.append(item.frame_bad_crc)

    for frame in selected:
      for _ in range(max(args.repeat, 1)):
        frames_to_send.append(frame)

  print(f"[TX] packets={len(built)} mode={args.mode} repeat={args.repeat} total_frames={len(frames_to_send)}")
  for item in built:
    print(
        f"[TX] {item.packet_name:<20} PID=0x{item.pid:02X} MID=0x{item.mid:02X} "
        f"valid_len={len(item.frame_valid)}"
    )

  if args.dry_run:
    for idx, frame in enumerate(frames_to_send, start=1):
      print(f"[DRY {idx:03d}] {frame_tools.bytes_to_hex(frame)}")
    return 0

  if not Path(args.port).exists():
    print(f"[TX] 串口不存在: {args.port}")
    return 1

  try:
    sent = _send_frames_raw(
        port=args.port,
        baudrate=args.baudrate,
        frames=frames_to_send,
        interval_ms=max(args.interval_ms, 0),
        read_back_ms=max(args.read_back_ms, 0),
    )
  except subprocess.CalledProcessError as exc:
    print(f"[TX] stty 配置失败: {exc}")
    return 1
  except PermissionError:
    print(f"[TX] 无权限访问串口 {args.port}，请确认用户在 dialout 组。")
    return 1
  except OSError as exc:
    print(f"[TX] 串口发送失败: {exc}")
    return 1

  print(f"[TX] 完成，已发送 {sent} 帧到 {args.port}")
  return 0


if __name__ == "__main__":
  raise SystemExit(main())
