"""
文 件 名: test_rscf_c_board_contract.py
作    者: Codex
生成日期: 2026-04-13
功能描述: RSCF_C 板级迁移源码契约测试
补    充: 仅校验工程配置与源码结构约束，不做硬件运行验证
"""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
CMAKE = ROOT / "CMakeLists.txt"
TRANSPORT_IF = ROOT / "USER/Modules/comm_manager/transports/transport_interface.h"
LED_C = ROOT / "USER/Modules/led/led.c"
IMU_C = ROOT / "USER/Modules/imu/IMU.c"
IOC = ROOT / "RSCF_C.ioc"
README = ROOT / "README.md"
HARDWARE_DOC = ROOT / "Docs/硬件配置说明.md"
PROTOCOL_JSON = ROOT / "mcu_comm/protocol_generator/protocol_definition.json"


def test_project_name_must_be_rscf_c():
    text = CMAKE.read_text(encoding="utf-8")

    assert "set(CMAKE_PROJECT_NAME RSCF_C)" in text


def test_default_comm_transport_must_be_usb_with_uart1_reserved():
    text = TRANSPORT_IF.read_text(encoding="utf-8")

    assert "#define MCU_COMM_DEFAULT_TRANSPORT MCU_COMM_TRANSPORT_USB" in text
    assert "#define MCU_COMM_DEFAULT_UART_INSTANCE MCU_COMM_UART_INSTANCE_USART1" in text


def test_led_module_must_target_rgb_led_instead_of_a_board_led_bank():
    text = LED_C.read_text(encoding="utf-8")

    assert "LED_R_GPIO_Port" in text
    assert "LED_G_GPIO_Port" in text
    assert "LED_B_GPIO_Port" in text
    assert "LED1_GPIO_Port" not in text
    assert "LED8_GPIO_Port" not in text


def test_imu_module_must_have_c_board_bmi088_path():
    text = IMU_C.read_text(encoding="utf-8")

    assert '#include "bmi088_driver.h"' in text
    assert "BOARD_RSCF_C" in text


def test_rscf_c_ioc_must_define_f407_c_board_resources():
    text = IOC.read_text(encoding="utf-8")

    assert "ProjectManager.ProjectName=RSCF_C" in text
    assert "Mcu.UserName=STM32F407IGHx" in text
    assert "PA9.Signal=USART1_TX" in text
    assert "PB7.Signal=USART1_RX" in text
    assert "PG14.Signal=USART6_TX" in text
    assert "PG9.Signal=USART6_RX" in text
    assert "PD0.Signal=CAN1_RX" in text
    assert "PD1.Signal=CAN1_TX" in text
    assert "PB5.Signal=CAN2_RX" in text
    assert "PB6.Signal=CAN2_TX" in text
    assert "PD14.Signal=S_TIM4_CH3" in text


def test_docs_must_describe_c_board_uart2_to_usart1_mapping():
    readme_text = README.read_text(encoding="utf-8")
    hardware_text = HARDWARE_DOC.read_text(encoding="utf-8")

    assert "外壳丝印 `UART2`" in readme_text
    assert "`USART1` (`PA9`/`PB7`)" in readme_text
    assert "外壳丝印 `UART2`" in hardware_text
    assert "`USART1` | `PA9 TX`, `PB7 RX`" in hardware_text


def test_protocol_generator_defaults_must_follow_c_board_uart2_mapping():
    text = PROTOCOL_JSON.read_text(encoding="utf-8")

    assert '"uart_instance": "USART1"' in text
    assert '"default_instance": "USART1"' in text
