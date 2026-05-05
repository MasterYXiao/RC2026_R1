from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
KFS_UART_CMD_C = ROOT / "USER/APP/kfs_uart_cmd.c"
KFS_UART_CMD_H = ROOT / "USER/APP/kfs_uart_cmd.h"
ROBOT_C = ROOT / "USER/APP/robot.c"
MAIN_C = ROOT / "Src/main.c"
USART_C = ROOT / "Src/usart.c"
IT_C = ROOT / "Src/stm32f4xx_it.c"
CUBEMX_CMAKE = ROOT / "cmake/stm32cubemx/CMakeLists.txt"


def test_kfs_uart6_signal_module_public_api_and_commands():
    header = KFS_UART_CMD_H.read_text(encoding="utf-8")
    source = KFS_UART_CMD_C.read_text(encoding="utf-8")

    assert "void KfsUartCmdInit(void);" in header
    assert "void KfsUartCmdProcess(void);" in header
    assert "void KfsUartCmdDecode(const uint8_t *data, uint16_t len);" in header
    assert '"RC0001R1"' in source
    assert '"RC0002R1"' in source
    assert "KFS_UART_CMD_FRAME_LEN" in source


def test_kfs_uart6_signal_module_registers_usart6_dma_callback():
    source = KFS_UART_CMD_C.read_text(encoding="utf-8")

    assert "huart6.hdmarx" in source
    assert "config.usart_handle = &huart6;" in source
    assert "config.module_callback = KfsUartCmdRxCallback;" in source
    assert "USARTRegister(&config)" in source


def test_kfs_uart6_signal_module_triggers_existing_kfs_entrypoints_from_task_context():
    source = KFS_UART_CMD_C.read_text(encoding="utf-8")
    process_pos = source.index("void KfsUartCmdProcess(void)")
    decode_pos = source.index("void KfsUartCmdDecode(const uint8_t *data, uint16_t len)")
    rx_callback = source[
        source.index("static void KfsUartCmdRxCallback"):
        source.index("static void KfsUartCmdPushBytesFromISR")
    ]

    assert "KfsTaskTriggerStart()" in source
    assert "KfsTaskTriggerVacuumPermit()" in source
    assert "KfsUartCmdDecode(&data, 1U)" in source[process_pos:decode_pos]
    assert "KfsUartCmdCheckWindow();" in source[decode_pos:]
    assert "KfsTaskTriggerStart()" not in rx_callback
    assert "KfsTaskTriggerVacuumPermit()" not in rx_callback


def test_robot_initializes_and_processes_kfs_uart6_before_kfs_task_tick():
    source = ROBOT_C.read_text(encoding="utf-8")
    uncommented = "\n".join(
        line for line in source.splitlines()
        if not line.lstrip().startswith("//")
    )

    assert '#include "kfs_uart_cmd.h"' in source
    assert "KfsUartCmdInit();" in source
    assert "KfsUartCmdProcess();" in source
    assert source.index("KfsTaskInit();") < source.index("KfsUartCmdInit();")
    assert uncommented.index("KfsUartCmdProcess();") < uncommented.index("KfsTask();")
    assert "SaberInit();" not in uncommented


def test_rscf_c_does_not_create_saber_uart6_task():
    robot_task = (ROOT / "USER/APP/robot_task.h").read_text(encoding="utf-8")
    saber_task_pos = robot_task.index("saberImuTopicTaskHandle = osThreadNew")
    guard_pos = robot_task.rfind("#if !defined(RSCF_C_PROJECT)", 0, saber_task_pos)
    end_pos = robot_task.find("#endif", saber_task_pos)

    assert guard_pos != -1
    assert end_pos != -1


def test_cubemx_generated_usart6_rx_dma_is_present_and_initialized_before_usart6():
    main = MAIN_C.read_text(encoding="utf-8")
    usart = USART_C.read_text(encoding="utf-8")
    it_source = IT_C.read_text(encoding="utf-8")
    cmake = CUBEMX_CMAKE.read_text(encoding="utf-8")

    assert "MX_DMA_Init();" in main
    assert main.index("MX_DMA_Init();") < main.index("MX_USART6_UART_Init();")
    assert "DMA_HandleTypeDef hdma_usart6_rx;" in usart
    assert "__HAL_LINKDMA(uartHandle,hdmarx,hdma_usart6_rx);" in usart
    assert "HAL_DMA_Init(&hdma_usart6_rx)" in usart
    assert "DMA2_Stream" in it_source and "HAL_DMA_IRQHandler(&hdma_usart6_rx);" in it_source
    assert "Src/dma.c" in cmake
