"""
文 件 名: test_saber_topic_and_comm_split_contract.py
作    者: Xuan
生成日期: 2026-04-08
功能描述: Saber IMU topic 与 RX/TX 通信任务拆分的源码契约测试
补    充: 仅校验源码结构约束，不做运行态硬件行为验证
"""

import re
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
IMU_H = ROOT / "USER/Modules/imu/IMU.h"
IMU_C = ROOT / "USER/Modules/imu/IMU.c"
ROBOT_C = ROOT / "USER/APP/robot.c"
ROBOT_TASK_H = ROOT / "USER/APP/robot_task.h"
ROBOT_CMD_C = ROOT / "USER/APP/cmd/robot_cmd.c"
CHASSIS_C = ROOT / "USER/APP/chassis/chassis.c"
MSG_CENTER_C = ROOT / "USER/Modules/message_center/message_center.c"
ROBOT_INTERFACE_C = ROOT / "USER/APP/robot_interface.c"


def canon(text: str) -> str:
    return re.sub(r"\s+", "", text)


def test_imu_module_exports_saber_topic_task_contract():
    header = IMU_H.read_text(encoding="utf-8")

    assert "SABER_IMU_TOPIC_NAME" in header
    assert "typedef struct" in header and "SaberImuTopicData_t" in header
    assert "void SaberTopicInit(void);" in header
    assert canon("void SaberPublishTask(void *argument);") in canon(header)
    assert canon("uint8_t SaberTryGetLatestTopicData(SaberImuTopicData_t *out);") in canon(header)


def test_saber_rx_callback_notifies_task_and_does_not_publish_topic_in_isr_path():
    source = IMU_C.read_text(encoding="utf-8")

    assert "static void Saber_RxCallback" in source
    assert "PubPushMessage(" not in re.search(
        r"static void Saber_RxCallback\(.*?\n\}",
        source,
        re.S,
    ).group(0)
    assert "vTaskNotifyGiveFromISR" in source or "xTaskNotifyFromISR" in source
    assert "SaberPublishTask" in source


def test_robot_core_task_runs_robot_cmd_fsm():
    source = ROBOT_C.read_text(encoding="utf-8")
    assert "RobotCmdTask();" in source


def test_robot_comm_is_split_into_rx_and_tx_tasks():
    source = ROBOT_TASK_H.read_text(encoding="utf-8")

    assert "StartRobotCommRxTask" in source
    assert "StartRobotCommTxTask" in source
    assert "robotCommRxTaskHandle" in source
    assert "robotCommTxTaskHandle" in source


def test_system_cmd_callback_no_longer_sends_immediately():
    source = ROBOT_CMD_C.read_text(encoding="utf-8")
    callback = re.search(r"void SystemCmdCallback\(void \*data\).*?\n\}", source, re.S)
    assert callback is not None
    callback_text = callback.group(0)

    assert "RobotCmdCommPublishNow();" not in callback_text
    assert "Comm_Batch_Begin();" not in callback_text
    assert "RobotSendSystemStatus(" not in callback_text


def test_robot_cmd_publish_tick_is_tx_helper_only_and_no_longer_advances_fsm():
    source = ROBOT_CMD_C.read_text(encoding="utf-8")
    match = re.search(r"void RobotCmdCommPublishTick\(void\).*?\n\}", source, re.S)
    assert match is not None
    publish_text = match.group(0)

    assert "RobotCmdTask();" not in publish_text
    assert "Comm_Batch_Begin();" not in publish_text
    assert "RobotCmdRefreshAllStatus();" in publish_text
    assert "RobotSendSystemStatus(" in publish_text


def test_chassis_no_longer_reads_saber_driver_fields_directly():
    source = CHASSIS_C.read_text(encoding="utf-8")

    assert "g_saber_instance->kalman_acc_data" not in source
    assert "g_saber_instance->kalman_gyro_data" not in source
    assert "g_saber_instance->euler_data" not in source


def test_message_center_uses_task_level_critical_sections():
    source = MSG_CENTER_C.read_text(encoding="utf-8")
    compact = canon(source)

    assert "taskENTER_CRITICAL" in source or "portENTER_CRITICAL" in source
    assert "taskEXIT_CRITICAL" in source or "portEXIT_CRITICAL" in source
    assert "PubPushMessage(" in source
    assert "SubGetMessage(" in source
    assert "PubPushMessageFromISR" not in compact


def test_robot_interface_imports_robot_def_for_board_macros():
    source = ROBOT_INTERFACE_C.read_text(encoding="utf-8")

    assert '#include "robot_def.h"' in source
