/*******************************************************************************

                      Copyright (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  File Name    : kfs_cfg.h
  Version      : V20260527.1
  Author       : Codex
  Created Date : 2026-05-27
  Description  : KFS 取放统一配置
  Supplement   : 集中管理 KFS 模式开关、流程参数与 UART 命令字

*******************************************************************************/

#ifndef KFS_CFG_H
#define KFS_CFG_H

#ifdef __cplusplus
extern "C" {
#endif

/* KFS_TEST=1 时使用延时自动推进 */
#define KFS_TEST 0U
/* KFS_CTL=1 时通过 USART1 命令释放信号量推进 */
#define KFS_CTL 1U

#if ((KFS_TEST + KFS_CTL) != 1U)
#error "KFS_TEST and KFS_CTL must be mutually exclusive, and exactly one mode must be enabled."
#endif

/* KFS 依赖的机构基础参数 */
#define MECHANISM_VACUUM_PUMP_ACTIVE_LEVEL    1U

#define MECHANISM_TELESCOPE_MOTOR_INDEX       0U
#define MECHANISM_GANTRY_MOTOR_A_INDEX        1U
#define MECHANISM_GANTRY_MOTOR_B_INDEX        2U
#define MECHANISM_ROTATE_MOTOR_A_INDEX        3U
#define MECHANISM_ROTATE_MOTOR_B_INDEX        4U

#define MECHANISM_TELESCOPE_MIN_POS_RAD       0.0f
#define MECHANISM_TELESCOPE_MAX_POS_RAD       13.89f
#define MECHANISM_TELESCOPE_HOME_POS_RAD      0.0f
#define MECHANISM_TELESCOPE_END_POS_RAD       14.1f

#define MECHANISM_GANTRY_POS_MIN_RAD          0.0f
#define MECHANISM_GANTRY_POS_MAX_RAD          13.4f
#define MECHANISM_GANTRY_MOTOR_A_ZERO_RAD     0.0f
#define MECHANISM_GANTRY_MOTOR_B_ZERO_RAD     0.0f
#define MECHANISM_GANTRY_MOTOR_A_DIR_SIGN     1.0f
#define MECHANISM_GANTRY_MOTOR_B_DIR_SIGN     (-1.0f)

#define MECHANISM_GANTRY_SYNC_KP              0.2f
#define MECHANISM_GANTRY_SYNC_VEL_KP          0.02f
#define MECHANISM_GANTRY_SYNC_MAX_CORR_RAD    0.2f

#define MECHANISM_GANTRY_USE_YAW_ASSIST       0
#define MECHANISM_GANTRY_YAW_ZERO_RAD         0.0f
#define MECHANISM_GANTRY_YAW_KP               0.0f
#define MECHANISM_GANTRY_YAW_MAX_CORR_RAD     0.0f

/* 双 DM 旋转机构 */
#define KFS_ROTATE_CMD_VEL_RADPS              0.5f
#define KFS_ROTATE_INIT_POS_A_RAD             (-1.44f)
#define KFS_ROTATE_END_POS_A_RAD              (-4.55f)
#define KFS_ROTATE_INIT_POS_B_RAD             (-1.72f)
#define KFS_ROTATE_END_POS_B_RAD              1.37f
#define KFS_ROTATE_ARRIVE_OFFSET_RAD          0.01f

/* 抓取阶段机构阈值 */
#define KFS_GANTRY_ARRIVE_OFFSET_RAD          0.5f
#define KFS_GANTRY_SYNC_TOL_RAD               0.5f
#define KFS_TELESCOPE_ARRIVE_OFFSET_RAD       0.5f

/* 放置阶段机构参数 */
#define KFS_PLACE_TELESCOPE_ARRIVE_OFFSET_RAD 0.5f
#define KFS_PLACE_TELESCOPE_MID_POS_RAD       3.0f
#define KFS_PLACE_MID_ROTATE_DELAY_MS         2000U

/* 公共节拍 */
#define KFS_PICK_SECOND_DELAY_MS              1000U
#define KFS_RELEASE_STABLE_DELAY_MS           3000U

/* 测试模式延时推进 */
#define KFS_TEST_PICK_FIRST_START_DELAY_MS    2000U
#define KFS_TEST_VACUUM_PERMIT_DELAY_MS       2000U
#define KFS_TEST_PLACE_FIRST_START_DELAY_MS   1000U
#define KFS_TEST_PLACE_SECOND_START_DELAY_MS  1000U
#define KFS_TEST_PLACE_RELEASE_DELAY_MS       1000U

/* UART 命令与缓冲区 */
#define KFS_UART_CMD_FRAME_LEN                8U
#define KFS_UART_CMD_DMA_CHUNK_SIZE           32U
#define KFS_UART_CMD_RX_RING_SIZE             64U

#define KFS_UART_CMD_PICK_FIRST_STR           "RCC001R1"
#define KFS_UART_CMD_VACUUM_PERMIT_STR        "RCC002R1"
#define KFS_UART_CMD_PLACE_FIRST_STR          "RCC011R1"
#define KFS_UART_CMD_PLACE_SECOND_STR         "RCC012R1"
#define KFS_UART_CMD_PLACE_RELEASE_STR        "RCC013R1"

#ifdef __cplusplus
}
#endif

#endif

/******************************** END OF FILE *********************************/
