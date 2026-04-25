#!/usr/bin/env python3
"""mcu_comm 协议离线构帧与 CRC 校验公共工具。"""

from __future__ import annotations

import json
import struct
from dataclasses import dataclass
from pathlib import Path
from typing import Dict, Iterable, List, Sequence, Set, Tuple


DEFAULT_HEADER = (0x52, 0x43)
DEFAULT_TAIL = 0xED


@dataclass
class BuiltFrame:
  """单个数据包构帧结果。"""

  packet_name: str
  pid: int
  mid: int
  heart: int
  frame_valid: bytes
  frame_bad_crc: bytes


def load_protocol(path: Path | str) -> Dict:
  """加载协议定义 JSON。"""
  with Path(path).open("r", encoding="utf-8") as f:
    return json.load(f)


def parse_int(value: int | str) -> int:
  """兼容十进制与 0x 前缀十六进制字符串。"""
  if isinstance(value, int):
    return value
  text = value.strip()
  if text.lower().startswith("0x"):
    return int(text, 16)
  return int(text, 10)


def select_packets(protocol: Dict, include_directions: Set[str]) -> List[Dict]:
  """按方向筛选数据包定义。"""
  packets: List[Dict] = []
  for packet in protocol.get("packets", []):
    if packet.get("direction") in include_directions:
      packets.append(packet)
  return packets


def choose_mcu_mid(packet: Dict, fallback_mid: int = 0x05) -> int:
  """从 target_mid 中优先选择 MCU MID（>=0x03）。"""
  target_mid = packet.get("target_mid", [])
  mids: List[int] = []
  if isinstance(target_mid, list):
    mids = [parse_int(x) for x in target_mid]
  elif target_mid:
    mids = [parse_int(target_mid)]

  for mid in mids:
    if mid >= 0x03:
      return mid
  if mids:
    return mids[0]
  return fallback_mid


def crc16_ccitt_false(data: bytes, poly: int = 0x1021, init: int = 0xFFFF) -> int:
  """CRC-16/CCITT-FALSE。"""
  crc = init & 0xFFFF
  for byte in data:
    crc ^= (byte << 8) & 0xFFFF
    for _ in range(8):
      if crc & 0x8000:
        crc = ((crc << 1) ^ poly) & 0xFFFF
      else:
        crc = (crc << 1) & 0xFFFF
  return crc


def _endianness_prefix(endianness: str) -> str:
  return ">" if endianness == "big" else "<"


def _sample_value(type_name: str, field_idx: int) -> int | float:
  """为离线构帧生成稳定样本值。"""
  if type_name in {"int8", "int8_t"}:
    return -40 + field_idx
  if type_name in {"uint8", "uint8_t"}:
    return 10 + field_idx
  if type_name in {"int16", "int16_t"}:
    return -1200 + field_idx * 17
  if type_name in {"uint16", "uint16_t"}:
    return 2000 + field_idx * 19
  if type_name in {"int32", "int32_t"}:
    return -320000 + field_idx * 23
  if type_name in {"uint32", "uint32_t"}:
    return 640000 + field_idx * 29
  if type_name in {"int64", "int64_t"}:
    return -7200000 + field_idx * 31
  if type_name in {"uint64", "uint64_t"}:
    return 8200000 + field_idx * 37
  if type_name == "float":
    return 1.25 + field_idx * 0.5
  if type_name == "double":
    return 2.5 + field_idx * 0.25
  raise ValueError(f"unsupported field type: {type_name}")


def _pack_field(type_name: str, value: int | float, endianness: str) -> bytes:
  prefix = _endianness_prefix(endianness)
  formats = {
      "int8": "b",
      "int8_t": "b",
      "uint8": "B",
      "uint8_t": "B",
      "int16": "h",
      "int16_t": "h",
      "uint16": "H",
      "uint16_t": "H",
      "int32": "i",
      "int32_t": "i",
      "uint32": "I",
      "uint32_t": "I",
      "int64": "q",
      "int64_t": "q",
      "uint64": "Q",
      "uint64_t": "Q",
      "float": "f",
      "double": "d",
  }
  if type_name not in formats:
    raise ValueError(f"unsupported field type: {type_name}")
  return struct.pack(prefix + formats[type_name], value)


def build_payload_for_packet(packet: Dict, endianness: str = "little") -> bytes:
  """构造 PID 对应数据段（仅 DATA 字节）。"""
  payload = bytearray()
  fields = packet.get("data_fields", [])
  for idx, field in enumerate(fields):
    field_type = field["type"]
    payload.extend(_pack_field(field_type, _sample_value(field_type, idx), endianness))
  return bytes(payload)


def build_frame_for_packet(
    packet: Dict,
    mid: int,
    heart: int = 0,
    endianness: str = "little",
    frame_header: Tuple[int, int] = DEFAULT_HEADER,
    frame_tail: int = DEFAULT_TAIL,
    crc_poly: int = 0x1021,
    crc_init: int = 0xFFFF,
) -> bytes:
  """根据 packet 定义构建单包完整帧。"""
  pid = parse_int(packet["pid"]) & 0xFF
  data = build_payload_for_packet(packet, endianness=endianness)
  packet_len = len(data) & 0xFF
  pl = (1 + 1 + packet_len) & 0xFF

  crc_input = bytes([pid, packet_len]) + data
  crc = crc16_ccitt_false(crc_input, poly=crc_poly, init=crc_init)

  frame = bytearray()
  frame.extend([frame_header[0] & 0xFF, frame_header[1] & 0xFF, heart & 0xFF, mid & 0xFF, pl])
  frame.extend([pid, packet_len])
  frame.extend(data)
  frame.extend([(crc >> 8) & 0xFF, crc & 0xFF, frame_tail & 0xFF])
  return bytes(frame)


def corrupt_frame_crc(frame: bytes) -> bytes:
  """故意篡改 CRC 低字节，生成错误帧。"""
  if len(frame) < 3:
    raise ValueError("frame too short")
  altered = bytearray(frame)
  altered[-2] ^= 0x01
  return bytes(altered)


def check_frame_crc(frame: bytes, crc_poly: int = 0x1021, crc_init: int = 0xFFFF) -> Dict:
  """检查完整帧 CRC。"""
  if len(frame) < 10:
    return {
        "match": False,
        "reason": "frame_too_short",
        "computed_crc": None,
        "frame_crc": None,
        "pl": None,
    }

  pl = frame[4]
  expected_total = 5 + pl + 3
  if len(frame) < expected_total:
    return {
        "match": False,
        "reason": "length_mismatch",
        "computed_crc": None,
        "frame_crc": None,
        "pl": pl,
    }

  payload = frame[5:5 + pl]
  frame_crc = (frame[5 + pl] << 8) | frame[5 + pl + 1]
  computed = crc16_ccitt_false(payload, poly=crc_poly, init=crc_init)

  return {
      "match": computed == frame_crc,
      "reason": "ok" if computed == frame_crc else "crc_mismatch",
      "computed_crc": computed,
      "frame_crc": frame_crc,
      "pl": pl,
  }


def build_frames_for_packets(
    protocol: Dict,
    packets: Sequence[Dict],
    mid_override: int | None = None,
) -> List[BuiltFrame]:
  """批量构造合法/非法帧。"""
  endianness = protocol.get("endianness", "little")
  crc_cfg = protocol.get("frame_format", {}).get("crc", {})
  crc_poly = parse_int(crc_cfg.get("polynomial", "0x1021"))
  crc_init = parse_int(crc_cfg.get("initial", "0xFFFF"))
  header_raw = protocol.get("frame_format", {}).get("header", [hex(DEFAULT_HEADER[0]), hex(DEFAULT_HEADER[1])])
  tail_raw = protocol.get("frame_format", {}).get("tail", hex(DEFAULT_TAIL))
  header = (parse_int(header_raw[0]), parse_int(header_raw[1]))
  tail = parse_int(tail_raw)

  built: List[BuiltFrame] = []
  for idx, packet in enumerate(packets):
    mid = mid_override if mid_override is not None else choose_mcu_mid(packet)
    heart = idx & 0xFF
    valid = build_frame_for_packet(
        packet,
        mid=mid,
        heart=heart,
        endianness=endianness,
        frame_header=header,
        frame_tail=tail,
        crc_poly=crc_poly,
        crc_init=crc_init,
    )
    built.append(
        BuiltFrame(
            packet_name=packet["name"],
            pid=parse_int(packet["pid"]),
            mid=mid,
            heart=heart,
            frame_valid=valid,
            frame_bad_crc=corrupt_frame_crc(valid),
        )
    )
  return built


def bytes_to_hex(data: bytes) -> str:
  """转可读十六进制字符串。"""
  return " ".join(f"{x:02X}" for x in data)
