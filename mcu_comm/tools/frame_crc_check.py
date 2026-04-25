#!/usr/bin/env python3
"""离线 CRC 正反例校验脚本。"""

from __future__ import annotations

import argparse
from datetime import datetime
from pathlib import Path
from typing import List, Set

import frame_tools


def _parse_directions(value: str) -> Set[str]:
  return {x.strip() for x in value.split(",") if x.strip()}


def _today_report_path(repo_root: Path) -> Path:
  date_str = datetime.now().strftime("%Y%m%d")
  out_dir = repo_root / "mcu_comm" / "docs" / "debug_reports"
  out_dir.mkdir(parents=True, exist_ok=True)
  return out_dir / f"{date_str}_offline_crc_report.md"


def main() -> int:
  parser = argparse.ArgumentParser(description="mcu_comm 离线 CRC 校验")
  parser.add_argument(
      "--protocol",
      default=str(Path(__file__).resolve().parents[1] / "protocol_generator" / "protocol_definition.json"),
      help="protocol_definition.json 路径",
  )
  parser.add_argument(
      "--directions",
      default="pc_to_mcu,bidirectional",
      help="参与构帧的方向集合，逗号分隔",
  )
  parser.add_argument(
      "--mid",
      default=None,
      help="覆盖 MID（如 0x05）",
  )
  parser.add_argument(
      "--report",
      default=None,
      help="报告输出路径（默认自动生成到 docs/debug_reports）",
  )
  parser.add_argument(
      "--show-frames",
      action="store_true",
      help="打印帧十六进制内容",
  )
  args = parser.parse_args()

  protocol_path = Path(args.protocol).resolve()
  protocol = frame_tools.load_protocol(protocol_path)
  dirs = _parse_directions(args.directions)
  packets = frame_tools.select_packets(protocol, dirs)
  mid_override = frame_tools.parse_int(args.mid) if args.mid else None

  built = frame_tools.build_frames_for_packets(protocol, packets, mid_override=mid_override)

  lines: List[str] = []
  lines.append("# MCU_COMM 离线 CRC 报告")
  lines.append("")
  lines.append(f"- 生成时间: {datetime.now().isoformat(timespec='seconds')}")
  lines.append(f"- 协议文件: `{protocol_path}`")
  lines.append(f"- 方向过滤: `{','.join(sorted(dirs))}`")
  lines.append("")
  lines.append("| Packet | PID | MID | Valid CRC | Bad CRC | 结论 |")
  lines.append("|---|---:|---:|---|---|---|")

  ok = True
  for item in built:
    valid_chk = frame_tools.check_frame_crc(item.frame_valid)
    bad_chk = frame_tools.check_frame_crc(item.frame_bad_crc)

    valid_result = "PASS" if valid_chk["match"] else "FAIL"
    bad_result = "PASS" if not bad_chk["match"] else "FAIL"
    passed = valid_chk["match"] and (not bad_chk["match"])
    verdict = "PASS" if passed else "FAIL"
    ok = ok and passed

    lines.append(
        f"| {item.packet_name} | 0x{item.pid:02X} | 0x{item.mid:02X} | "
        f"{valid_result} (0x{valid_chk.get('computed_crc', 0):04X}) | "
        f"{bad_result} (frame=0x{bad_chk.get('frame_crc', 0):04X}) | {verdict} |"
    )

    print(
        f"[CRC] {item.packet_name:<20} PID=0x{item.pid:02X} MID=0x{item.mid:02X} "
        f"valid={valid_result} bad={bad_result}"
    )
    if args.show_frames:
      print(f"  VALID: {frame_tools.bytes_to_hex(item.frame_valid)}")
      print(f"  BAD  : {frame_tools.bytes_to_hex(item.frame_bad_crc)}")

  if not built:
    ok = False
    lines.append("")
    lines.append("未匹配到可用数据包。")
    print("[CRC] 未匹配到数据包，请检查 --directions 参数。")

  if args.report:
    report_path = Path(args.report).resolve()
    report_path.parent.mkdir(parents=True, exist_ok=True)
  else:
    repo_root = Path(__file__).resolve().parents[2]
    report_path = _today_report_path(repo_root)

  report_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
  print(f"[CRC] 报告已写入: {report_path}")
  return 0 if ok else 1


if __name__ == "__main__":
  raise SystemExit(main())
