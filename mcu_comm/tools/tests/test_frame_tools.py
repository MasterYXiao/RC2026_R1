#!/usr/bin/env python3
"""frame_tools 离线校验测试。"""

import pathlib
import sys
import unittest


REPO_ROOT = pathlib.Path(__file__).resolve().parents[3]
TOOLS_DIR = REPO_ROOT / "mcu_comm" / "tools"
PROTOCOL_JSON = REPO_ROOT / "mcu_comm" / "protocol_generator" / "protocol_definition.json"

if str(TOOLS_DIR) not in sys.path:
  sys.path.insert(0, str(TOOLS_DIR))

import frame_tools  # noqa: E402


class FrameToolsTest(unittest.TestCase):
  """frame_tools 核心逻辑测试。"""

  def test_load_protocol_success(self):
    protocol = frame_tools.load_protocol(PROTOCOL_JSON)
    self.assertIn("packets", protocol)
    self.assertGreater(len(protocol["packets"]), 0)

  def test_build_valid_frame_has_consistent_crc(self):
    protocol = frame_tools.load_protocol(PROTOCOL_JSON)
    packet = frame_tools.select_packets(protocol, include_directions={"pc_to_mcu", "bidirectional"})[0]
    frame = frame_tools.build_frame_for_packet(packet, mid=0x05, heart=0x11)
    check = frame_tools.check_frame_crc(frame)

    self.assertTrue(check["match"])
    self.assertEqual(check["computed_crc"], check["frame_crc"])

  def test_corrupted_crc_frame_is_rejected(self):
    protocol = frame_tools.load_protocol(PROTOCOL_JSON)
    packet = frame_tools.select_packets(protocol, include_directions={"pc_to_mcu", "bidirectional"})[0]
    valid = frame_tools.build_frame_for_packet(packet, mid=0x05, heart=0x22)
    bad = frame_tools.corrupt_frame_crc(valid)
    check = frame_tools.check_frame_crc(bad)

    self.assertFalse(check["match"])

  def test_build_all_pc_to_mcu_and_bidirectional_packets(self):
    protocol = frame_tools.load_protocol(PROTOCOL_JSON)
    packets = frame_tools.select_packets(protocol, include_directions={"pc_to_mcu", "bidirectional"})

    self.assertGreater(len(packets), 0)
    for idx, packet in enumerate(packets):
      frame = frame_tools.build_frame_for_packet(packet, mid=0x05, heart=idx)
      check = frame_tools.check_frame_crc(frame)
      self.assertTrue(check["match"], msg=f"PID {packet['pid']} CRC mismatch")


if __name__ == "__main__":
  unittest.main(verbosity=2)
