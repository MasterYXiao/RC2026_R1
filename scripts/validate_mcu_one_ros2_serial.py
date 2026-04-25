#!/usr/bin/env python3
from __future__ import annotations

import json
import os
import re
import signal
import subprocess
import sys
import termios
import time
from collections import Counter
from datetime import datetime
from pathlib import Path
from typing import Any

ROOT = Path(__file__).resolve().parents[1]
ROS_SETUP = "/opt/ros/humble/setup.bash"
PKG_SETUP = ROOT / "mcu_comm/ros2_package/install/setup.bash"
PARAM_FILE = ROOT / "mcu_comm/config/mcu_one_serial_ttyUSB0.yaml"
LOG_DIR = ROOT / "logs/ros2_validation"
PORT = "/dev/ttyUSB0"
BAUD = 115200
RAW_SAMPLE_SEC = 5.0
ROS_WARMUP_SEC = 4.0
HZ_SAMPLE_SEC = 12.0
TOPICS_TO_MEASURE = ["/odom", "/imu/data"]
STATUS_TOPIC = "/mcu_one_serial_node/status"
NODE_NAME = "mcu_one_serial_node"
HEADER = (0x52, 0x43)
TAIL = 0xED
CRC_INIT = 0xFFFF
CRC_POLY = 0x1021


def timestamp() -> str:
    return datetime.now().strftime("%Y%m%d_%H%M%S")


def run_bash(command: str, timeout: float = 30.0) -> subprocess.CompletedProcess[str]:
    wrapped = f"source {ROS_SETUP} && source {PKG_SETUP} && {command}"
    return subprocess.run(
        ["bash", "-lc", wrapped],
        cwd=ROOT,
        text=True,
        capture_output=True,
        timeout=timeout,
    )


def ensure_paths() -> None:
    if not Path(ROS_SETUP).exists():
        raise FileNotFoundError(f"ROS2 setup not found: {ROS_SETUP}")
    if not PKG_SETUP.exists():
        raise FileNotFoundError(f"Package setup not found: {PKG_SETUP}")
    if not PARAM_FILE.exists():
        raise FileNotFoundError(f"Param file not found: {PARAM_FILE}")
    if not Path(PORT).exists():
        raise FileNotFoundError(f"Serial port not found: {PORT}")
    LOG_DIR.mkdir(parents=True, exist_ok=True)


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


def parse_frames(stream: bytes) -> dict[str, Any]:
    valid = 0
    invalid = 0
    mids = Counter()
    pids = Counter()
    idx = 0
    while idx + 10 <= len(stream):
        if stream[idx] != HEADER[0] or stream[idx + 1] != HEADER[1]:
            idx += 1
            continue
        pl = stream[idx + 4]
        total = 5 + pl + 3
        if idx + total > len(stream):
            break
        frame = stream[idx: idx + total]
        if frame[-1] != TAIL:
            invalid += 1
            idx += 1
            continue
        payload = frame[5: 5 + pl]
        frame_crc = (frame[5 + pl] << 8) | frame[5 + pl + 1]
        computed_crc = crc16_ccitt_false(payload)
        if computed_crc == frame_crc and pl >= 2:
            valid += 1
            mids[frame[3]] += 1
            pids[payload[0]] += 1
            idx += total
        else:
            invalid += 1
            idx += 1
    return {
        "valid_frames": valid,
        "invalid_frames": invalid,
        "mid_histogram": {f"0x{k:02X}": v for k, v in mids.items()},
        "pid_histogram": {f"0x{k:02X}": v for k, v in pids.items()},
    }


def sample_raw_serial(duration_sec: float) -> dict[str, Any]:
    fd = os.open(PORT, os.O_RDONLY | os.O_NOCTTY)
    try:
        attrs = termios.tcgetattr(fd)
        attrs[0] = 0
        attrs[1] = 0
        attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
        attrs[3] = 0
        attrs[4] = termios.B115200
        attrs[5] = termios.B115200
        attrs[6][termios.VMIN] = 0
        attrs[6][termios.VTIME] = 1
        termios.tcsetattr(fd, termios.TCSANOW, attrs)
        termios.tcflush(fd, termios.TCIFLUSH)
        start = time.time()
        chunks: list[bytes] = []
        while time.time() - start < duration_sec:
            try:
                chunk = os.read(fd, 4096)
            except BlockingIOError:
                chunk = b""
            if chunk:
                chunks.append(chunk)
            else:
                time.sleep(0.01)
        elapsed = time.time() - start
    finally:
        os.close(fd)
    data = b"".join(chunks)
    parsed = parse_frames(data)
    return {
        "duration_sec": round(elapsed, 3),
        "raw_bytes": len(data),
        "raw_bytes_per_sec": round(len(data) / elapsed, 3) if elapsed > 0 else 0.0,
        "frame_rate_hz": round(parsed["valid_frames"] / elapsed, 3) if elapsed > 0 else 0.0,
        **parsed,
    }


def launch_node(log_path: Path) -> subprocess.Popen[str]:
    command = (
        f"source {ROS_SETUP} && source {PKG_SETUP} && "
        f"ros2 run mcu_comm mcu_comm_node --ros-args --params-file {PARAM_FILE} "
        f"-r __node:={NODE_NAME}"
    )
    log_handle = log_path.open("w", encoding="utf-8")
    process = subprocess.Popen(
        ["bash", "-lc", command],
        cwd=ROOT,
        stdout=log_handle,
        stderr=subprocess.STDOUT,
        text=True,
        preexec_fn=os.setsid,
    )
    process._log_handle = log_handle  # type: ignore[attr-defined]
    return process


def stop_node(process: subprocess.Popen[str]) -> None:
    if process.poll() is None:
        os.killpg(os.getpgid(process.pid), signal.SIGINT)
        try:
            process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            os.killpg(os.getpgid(process.pid), signal.SIGTERM)
            process.wait(timeout=5)
    log_handle = getattr(process, "_log_handle", None)
    if log_handle is not None:
        log_handle.close()


def parse_average_rate(output: str) -> float | None:
    matches = re.findall(r"average rate:\s*([0-9.]+)", output)
    if not matches:
        return None
    return float(matches[-1])


def topic_exists(topic_list: str, topic: str) -> bool:
    return topic in {line.strip() for line in topic_list.splitlines() if line.strip()}


def measure_topic_hz(topic: str, duration_sec: float) -> dict[str, Any]:
    cmd = f"timeout {duration_sec:.0f}s ros2 topic hz {topic}"
    result = run_bash(cmd, timeout=duration_sec + 10)
    return {
        "topic": topic,
        "returncode": result.returncode,
        "average_rate_hz": parse_average_rate(result.stdout + result.stderr),
        "stdout": result.stdout,
        "stderr": result.stderr,
    }


def echo_one(topic: str, timeout_sec: float = 5.0) -> dict[str, Any]:
    cmd = f"timeout {timeout_sec:.0f}s ros2 topic echo {topic} --once"
    result = run_bash(cmd, timeout=timeout_sec + 10)
    return {
        "topic": topic,
        "returncode": result.returncode,
        "received": bool(result.stdout.strip()),
        "stdout": result.stdout,
        "stderr": result.stderr,
    }


def detect_connection(log_text: str) -> bool:
    return "Connected to MCU" in log_text or "Reconnect transport restarted, waiting for MCU data" not in log_text


def evaluate_requirement(rate: float | None, target_hz: float = 100.0, tolerance: float = 0.9) -> bool:
    if rate is None:
        return False
    return rate >= target_hz * tolerance


def main() -> int:
    ensure_paths()
    stamp = timestamp()
    raw_log = LOG_DIR / f"raw_sample_{stamp}.bin"
    node_log = LOG_DIR / f"mcu_one_node_{stamp}.log"
    result_json = LOG_DIR / f"validation_{stamp}.json"
    report_md = LOG_DIR / f"validation_{stamp}.md"

    results: dict[str, Any] = {
        "port": PORT,
        "baud": BAUD,
        "device_mid": 5,
        "param_file": str(PARAM_FILE.relative_to(ROOT)),
    }

    raw = sample_raw_serial(RAW_SAMPLE_SEC)
    results["raw_serial"] = raw
    raw_bytes = raw.get("raw_bytes", 0)
    raw_frames = raw.get("valid_frames", 0)
    raw_log.write_bytes(json.dumps(raw, ensure_ascii=False, indent=2).encode("utf-8"))

    topic_rates: list[dict[str, Any]] = []
    topic_echoes: list[dict[str, Any]] = []
    topic_list_text = ""
    node_list_text = ""
    node = launch_node(node_log)
    try:
        time.sleep(ROS_WARMUP_SEC)
        node_list = run_bash("ros2 node list", timeout=10)
        topic_list = run_bash("ros2 topic list", timeout=10)
        node_list_text = node_list.stdout
        topic_list_text = topic_list.stdout

        for topic in TOPICS_TO_MEASURE:
            if topic_exists(topic_list_text, topic):
                topic_echoes.append(echo_one(topic))
                topic_rates.append(measure_topic_hz(topic, HZ_SAMPLE_SEC))
        if topic_exists(topic_list_text, STATUS_TOPIC):
            topic_rates.append(measure_topic_hz(STATUS_TOPIC, 6.0))
    finally:
        stop_node(node)

    log_text = node_log.read_text(encoding="utf-8", errors="replace") if node_log.exists() else ""
    results["ros2"] = {
        "node_list": node_list_text.splitlines(),
        "topic_list": topic_list_text.splitlines(),
        "connected_hint": detect_connection(log_text),
        "topic_echo": topic_echoes,
        "topic_rates": topic_rates,
        "node_log": str(node_log.relative_to(ROOT)),
    }

    summary = {
        entry["topic"]: {
            "average_rate_hz": entry["average_rate_hz"],
            "meets_100hz": evaluate_requirement(entry["average_rate_hz"]),
        }
        for entry in topic_rates
        if entry["topic"] in TOPICS_TO_MEASURE
    }
    results["summary"] = {
        "raw_bytes": raw_bytes,
        "raw_valid_frames": raw_frames,
        "raw_frame_rate_hz": raw.get("frame_rate_hz"),
        "topic_rate_summary": summary,
    }

    result_json.write_text(json.dumps(results, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")

    lines = [
        "# MCU ONE Serial ROS2 Validation",
        "",
        f"- Time: `{stamp}`",
        f"- Port: `{PORT}`",
        f"- Baud: `{BAUD}`",
        f"- Param file: `{PARAM_FILE.relative_to(ROOT)}`",
        "",
        "## Raw Serial",
        "",
        f"- Bytes: `{raw_bytes}`",
        f"- Bytes/s: `{raw.get('raw_bytes_per_sec')}`",
        f"- Estimated valid frames: `{raw_frames}`",
        f"- Estimated frame rate: `{raw.get('frame_rate_hz')}` Hz",
        f"- MID histogram: `{raw.get('mid_histogram')}`",
        f"- PID histogram: `{raw.get('pid_histogram')}`",
        "- Note: raw-frame estimate is heuristic; ROS2 topic rate is the authoritative acceptance signal.",
        "",
        "## ROS2",
        "",
        f"- Node log: `{node_log.relative_to(ROOT)}`",
        f"- Connected hint: `{results['ros2']['connected_hint']}`",
        f"- Topics seen: `{results['ros2']['topic_list']}`",
        "",
        "## Topic Rates",
        "",
    ]
    for entry in topic_rates:
        lines.append(
            f"- `{entry['topic']}`: rate=`{entry['average_rate_hz']}` Hz meets_100hz=`{evaluate_requirement(entry['average_rate_hz'])}`"
        )
    report_md.write_text("\n".join(lines) + "\n", encoding="utf-8")

    print(result_json.relative_to(ROOT))
    print(report_md.relative_to(ROOT))
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as exc:
        print(f"[ERROR] {exc}", file=sys.stderr)
        raise
