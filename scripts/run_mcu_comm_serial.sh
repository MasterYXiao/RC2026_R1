#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
INSTALL_DIR="${MCU_COMM_ROS2_INSTALL_DIR:-/tmp/mcu_comm_ros2_install_active}"
PORT_NAME="${MCU_COMM_PORT_NAME:-/dev/serial/by-id/usb-NCUEmbedded_Virtual_ComPort_347D38553133-if00}"
BAUD_RATE="${MCU_COMM_BAUD_RATE:-115200}"
DEVICE_MID="${MCU_COMM_DEVICE_MID:-5}"
DEBUG_ENABLED="${MCU_COMM_DEBUG_ENABLED:-false}"

set +u
source /opt/ros/humble/setup.bash
source "${INSTALL_DIR}/share/mcu_comm/local_setup.bash"
set -u
export LD_LIBRARY_PATH="${ROOT_DIR}/mcu_comm/ros2_package/third_party/soulde_usb2can/lib:${LD_LIBRARY_PATH:-}"

pkill -f 'ros2 run mcu_comm mcu_comm_node --ros-args -p transport_type:=serial' || true
pkill -f '/lib/mcu_comm/mcu_comm_node --ros-args -p transport_type:=serial' || true

exec "${INSTALL_DIR}/lib/mcu_comm/mcu_comm_node" \
  --ros-args \
  -p transport_type:=serial \
  -p fallback_transport_type:=serial \
  -p port_name:="${PORT_NAME}" \
  -p baud_rate:="${BAUD_RATE}" \
  -p device_mid:="${DEVICE_MID}" \
  -p debug_enabled:="${DEBUG_ENABLED}"
