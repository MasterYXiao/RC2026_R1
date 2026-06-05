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
#define MECHANISM_TELESCOPE_MOTOR_INDEX       0U
#define MECHANISM_GANTRY_MOTOR_A_INDEX        1U
#define MECHANISM_GANTRY_MOTOR_B_INDEX        2U

//伸缩机构参数
#define MECHANISM_TELESCOPE_MIN_POS_RAD       0.0f
#define MECHANISM_TELESCOPE_MAX_POS_RAD       13.89f
#define KFS_PLACE_TELESCOPE_MID_POS_RAD       2.65f
#define KFS_TELESCOPE_ARRIVE_OFFSET_RAD       0.2f
#define MECHANISM_TELESCOPE_CMD_MAX_VEL_RADPS        (20.0f)
#define MECHANISM_TELESCOPE_CMD_MAX_ACC_UP_RADPS2    (10.0f)
#define MECHANISM_TELESCOPE_CMD_MAX_DEC_DOWN_RADPS2  (10.0f)
#define MECHANISM_TELESCOPE_CMD_STOP_POS_RAD         (0.005f)

//龙门机构参数
#define MECHANISM_GANTRY_POS_MIN_RAD          0.0f
#define MECHANISM_GANTRY_POS_MAX_RAD          13.4f
#define MECHANISM_GANTRY_MOTOR_A_DIR_SIGN     1.0f
#define MECHANISM_GANTRY_MOTOR_B_DIR_SIGN     (-1.0f)
#define KFS_GANTRY_ARRIVE_OFFSET_RAD          0.5f
#define KFS_GANTRY_SYNC_TOL_RAD               0.5f

#define MECHANISM_GANTRY_SYNC_KP              0.2f
#define MECHANISM_GANTRY_SYNC_VEL_KP          0.02f
#define MECHANISM_GANTRY_SYNC_MAX_CORR_RAD    0.2f

//龙门速度规划控制周期
#define MECHANISM_GANTRY_CTRL_PERIOD_S            (0.005f)
//龙门最大运行速度
#define MECHANISM_GANTRY_CMD_MAX_VEL_RADPS        (40.0f)
//龙门最大加速度
#define MECHANISM_GANTRY_CMD_MAX_ACC_UP_RADPS2    (30.0f)
//龙门最大减速度
#define MECHANISM_GANTRY_CMD_MAX_DEC_DOWN_RADPS2  (30.0f)
//龙门判停位置误差
#define MECHANISM_GANTRY_CMD_STOP_POS_RAD         (0.005f)
//龙门同步修正融合步长
#define MECHANISM_GANTRY_SYNC_BLEND_STEP          (0.01f)

//2006 电机参数
//伸缩机构位置环最大输出角速度
#define MECHANISM_DJI_ANGLE_MAX_OUT_RADPS         (40.0f)
//2006 电机速度环最大输出电流
#define MECHANISM_DJI_SPEED_MAX_OUT_MA            (9000.0f)
//2006 电机速度环积分限幅
#define MECHANISM_DJI_SPEED_INTEGRAL_LIMIT_MA     (5000.0f)


/* 双 DM 旋转机构 */

#define KFS_ROTATE_CMD_VEL_RADPS              1.0f

#define KFS_ROTATE_INIT_POS_A_RAD             (-1.498f)
#define KFS_ROTATE_END_POS_A_RAD              (-4.55f)
#define KFS_ROTATE_MID_POS_A_RAD              (-3.056f)

#define KFS_ROTATE_INIT_POS_B_RAD             (-1.697f)
#define KFS_ROTATE_END_POS_B_RAD              1.37f
#define KFS_ROTATE_MID_POS_B_RAD              (-0.137f)

#define KFS_ROTATE_ARRIVE_OFFSET_RAD          0.01f
//BMI088 IMU 角度补偿（正值表示目标俯仰角大于水平面）
#define IMU_OFFSET                            0U
#define KFS_IMU_INIT_TARGET_ROLL_DEG          0.0f
#define KFS_IMU_END_TARGET_ROLL_DEG           0.0f
#define KFS_IMU_ROLL_TO_MOTOR_RAD_PER_DEG     (0.0174532925f)
//手动角度补偿
#define MANUAL_OFFSET                         1U
#define KFS_MANUAL_OFFSET_STEP_RAD            (0.01)

/* 延时 */
//伸缩机构到中间位之后”的等待时间
#define KFS_PLACE_MID_ROTATE_DELAY_MS         2000U
//“关闭真空释放 KFS 之后”的稳定等待时间
#define KFS_RELEASE_STABLE_DELAY_MS           2000U

/* 测试模式延时推进 */
#define KFS_TEST_PICK_FIRST_START_DELAY_MS    2000U
#define KFS_TEST_VACUUM_PERMIT_DELAY_MS       2000U
//“第一抓完成后，到第二抓开始前”的等待时间
#define KFS_PICK_SECOND_DELAY_MS              1000U

#define KFS_TEST_PLACE_FIRST_START_DELAY_MS   2000U
#define KFS_TEST_PLACE_SECOND_START_DELAY_MS  2000U
#define KFS_TEST_PLACE_RELEASE_DELAY_MS       2000U

/* UART 命令与缓冲区 */
#define KFS_UART_CMD_FRAME_LEN                8U
#define KFS_UART_CMD_DMA_CHUNK_SIZE           32U
#define KFS_UART_CMD_RX_RING_SIZE             64U

//R1取KFS
#define KFS_UART_CMD_PICK_START_STR           "RCC001R1"
#define KFS_UART_CMD_VACUUM_PERMIT_STR        "RCC002R1"
//R1放KFS
#define KFS_UART_CMD_PLACE_SECOND_STR         "RCC011R1"
#define KFS_UART_CMD_PLACE_RELEASE_STR        "RCC012R1"
//调整机械臂角度
#define KFS_UART_CMD_MANUAL_OFFSET_PLUS_STR   "RCC111R1"
#define KFS_UART_CMD_MANUAL_OFFSET_MINUS_STR  "RCC112R1"


#ifdef __cplusplus
}
#endif

#endif

/******************************** END OF FILE *********************************/
