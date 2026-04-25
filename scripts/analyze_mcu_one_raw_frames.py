#!/usr/bin/env python3
from __future__ import annotations

import json
import os
import termios
import time
from collections import Counter
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PORT = '/dev/ttyUSB0'
BAUD = termios.B115200
DURATION_SEC = 5.0
HEADER1 = 0x52
HEADER2 = 0x43
TAIL = 0xED
CRC_INIT = 0xFFFF
CRC_POLY = 0x1021
LOG_DIR = ROOT / 'logs/ros2_validation'
PROTO_JSON = ROOT / 'mcu_comm/protocol_generator/protocol_definition.json'

TYPE_SIZE = {
    'int8':1,'int8_t':1,'uint8':1,'uint8_t':1,'int16':2,'int16_t':2,'uint16':2,'uint16_t':2,
    'int32':4,'int32_t':4,'uint32':4,'uint32_t':4,'int64':8,'int64_t':8,'uint64':8,'uint64_t':8,
    'float':4,'double':8,
}

@dataclass
class OuterFrame:
    t: float
    heart: int
    mid: int
    pl: int
    payload: bytes
    crc: int
    packets: list[dict]


def crc16_ccitt_false(data: bytes, poly: int = CRC_POLY, init: int = CRC_INIT) -> int:
    crc = init & 0xFFFF
    for byte in data:
        crc ^= (byte << 8) & 0xFFFF
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ poly) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc


def load_pid_meta() -> dict[int, dict]:
    protocol = json.loads(PROTO_JSON.read_text())
    out = {}
    for pkt in protocol['packets']:
        pid = int(pkt['pid'], 16) if isinstance(pkt['pid'], str) and pkt['pid'].startswith('0x') else int(pkt['pid'])
        size = sum(TYPE_SIZE[f['type']] for f in pkt.get('data_fields', []))
        out[pid] = {'name': pkt['name'], 'direction': pkt.get('direction'), 'data_len': size}
    return out


def split_payload(payload: bytes, pid_meta: dict[int, dict]) -> tuple[list[dict], bool]:
    packets = []
    offset = 0
    while offset + 2 <= len(payload):
        pid = payload[offset]
        ln = payload[offset + 1]
        offset += 2
        if offset + ln > len(payload):
            return packets, False
        data = payload[offset:offset+ln]
        meta = pid_meta.get(pid, {})
        packets.append({
            'pid': pid,
            'len': ln,
            'name': meta.get('name', 'UNKNOWN'),
            'expected_len': meta.get('data_len'),
            'len_matches_schema': (meta.get('data_len') == ln) if meta.get('data_len') is not None else None,
            'data_hex_prefix': data[:16].hex(),
        })
        offset += ln
    return packets, offset == len(payload)


def sample_and_parse(duration_sec: float = DURATION_SEC) -> dict:
    pid_meta = load_pid_meta()
    fd = os.open(PORT, os.O_RDONLY | os.O_NOCTTY)
    attrs = termios.tcgetattr(fd)
    attrs[0] = 0
    attrs[1] = 0
    attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
    attrs[3] = 0
    attrs[4] = BAUD
    attrs[5] = BAUD
    attrs[6][termios.VMIN] = 0
    attrs[6][termios.VTIME] = 1
    termios.tcsetattr(fd, termios.TCSANOW, attrs)
    termios.tcflush(fd, termios.TCIFLUSH)

    WAIT_H1, WAIT_H2, WAIT_HEART, WAIT_MID, WAIT_PL, WAIT_PAYLOAD, WAIT_CRC_H, WAIT_CRC_L, WAIT_TAIL = range(9)
    state = WAIT_H1
    current = {'heart':0, 'mid':0, 'pl':0, 'payload':bytearray(), 'crc_h':0, 'crc_l':0}
    raw = bytearray()
    frames: list[OuterFrame] = []
    crc_fail = 0
    tail_fail = 0
    split_fail = 0
    oversize = 0
    start = time.time()

    try:
        while time.time() - start < duration_sec:
            chunk = os.read(fd, 4096)
            if not chunk:
                time.sleep(0.005)
                continue
            now = time.time()
            raw.extend(chunk)
            for b in chunk:
                if state == WAIT_H1:
                    if b == HEADER1:
                        current = {'heart':0, 'mid':0, 'pl':0, 'payload':bytearray(), 'crc_h':0, 'crc_l':0}
                        state = WAIT_H2
                elif state == WAIT_H2:
                    if b == HEADER2:
                        state = WAIT_HEART
                    else:
                        state = WAIT_H1
                elif state == WAIT_HEART:
                    current['heart'] = b
                    state = WAIT_MID
                elif state == WAIT_MID:
                    current['mid'] = b
                    state = WAIT_PL
                elif state == WAIT_PL:
                    current['pl'] = b
                    current['payload'] = bytearray()
                    if b > 255:
                        oversize += 1
                        state = WAIT_H1
                    elif b == 0:
                        state = WAIT_CRC_H
                    else:
                        state = WAIT_PAYLOAD
                elif state == WAIT_PAYLOAD:
                    current['payload'].append(b)
                    if len(current['payload']) >= current['pl']:
                        state = WAIT_CRC_H
                elif state == WAIT_CRC_H:
                    current['crc_h'] = b
                    state = WAIT_CRC_L
                elif state == WAIT_CRC_L:
                    current['crc_l'] = b
                    state = WAIT_TAIL
                elif state == WAIT_TAIL:
                    if b == TAIL:
                        frame_crc = (current['crc_h'] << 8) | current['crc_l']
                        computed = crc16_ccitt_false(bytes(current['payload']))
                        if computed == frame_crc:
                            packets, ok = split_payload(bytes(current['payload']), pid_meta)
                            if not ok:
                                split_fail += 1
                            frames.append(OuterFrame(
                                t=now,
                                heart=current['heart'],
                                mid=current['mid'],
                                pl=current['pl'],
                                payload=bytes(current['payload']),
                                crc=frame_crc,
                                packets=packets,
                            ))
                        else:
                            crc_fail += 1
                    else:
                        tail_fail += 1
                    state = WAIT_H1
    finally:
        os.close(fd)

    heart_gaps = []
    missing_heart_frames = 0
    for prev, cur in zip(frames, frames[1:]):
        expected = (prev.heart + 1) & 0xFF
        if cur.heart != expected:
            delta = (cur.heart - expected) & 0xFF
            missing_heart_frames += delta
            heart_gaps.append({'prev': prev.heart, 'cur': cur.heart, 'missing_between': delta})

    packet_counter = Counter()
    packet_rate = {}
    packet_examples = {}
    pl_counter = Counter()
    outer_intervals = []
    for i, frame in enumerate(frames):
        pl_counter[frame.pl] += 1
        if i:
            outer_intervals.append(frame.t - frames[i-1].t)
        for pkt in frame.packets:
            key = f"0x{pkt['pid']:02X}"
            packet_counter[key] += 1
            packet_examples.setdefault(key, pkt)

    elapsed = max(time.time() - start, 1e-6)
    for key, count in packet_counter.items():
        packet_rate[key] = round(count / elapsed, 3)

    result = {
        'port': PORT,
        'duration_sec': round(elapsed, 3),
        'raw_bytes': len(raw),
        'raw_bytes_per_sec': round(len(raw) / elapsed, 3),
        'outer_frames_ok': len(frames),
        'outer_frame_rate_hz': round(len(frames) / elapsed, 3),
        'outer_crc_fail': crc_fail,
        'outer_tail_fail': tail_fail,
        'outer_split_fail': split_fail,
        'heart_gap_events': heart_gaps[:20],
        'heart_gap_count': len(heart_gaps),
        'missing_heart_frames_total': missing_heart_frames,
        'mid_histogram': dict(Counter(f"0x{f.mid:02X}" for f in frames)),
        'pl_histogram': dict(sorted(pl_counter.items())),
        'packet_histogram': dict(packet_counter),
        'packet_rate_hz': packet_rate,
        'packet_examples': packet_examples,
        'outer_interval_avg_ms': round((sum(outer_intervals)/len(outer_intervals))*1000, 3) if outer_intervals else None,
        'outer_interval_min_ms': round(min(outer_intervals)*1000, 3) if outer_intervals else None,
        'outer_interval_max_ms': round(max(outer_intervals)*1000, 3) if outer_intervals else None,
        'first_frames': [
            {
                'heart': f.heart,
                'mid': f.mid,
                'pl': f.pl,
                'packet_names': [p['name'] for p in f.packets],
                'packet_lens': [p['len'] for p in f.packets],
                'payload_hex_prefix': f.payload[:48].hex(),
            }
            for f in frames[:5]
        ],
    }
    return result, bytes(raw)


def main():
    LOG_DIR.mkdir(parents=True, exist_ok=True)
    stamp = time.strftime('%Y%m%d_%H%M%S')
    result, raw = sample_and_parse()
    raw_path = LOG_DIR / f'raw_frames_{stamp}.bin'
    json_path = LOG_DIR / f'raw_frames_{stamp}.json'
    raw_path.write_bytes(raw)
    json_path.write_text(json.dumps(result, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    print(raw_path.relative_to(ROOT))
    print(json_path.relative_to(ROOT))
    print(json.dumps(result, ensure_ascii=False, indent=2))

if __name__ == '__main__':
    main()
