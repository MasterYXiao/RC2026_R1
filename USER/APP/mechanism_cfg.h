/*******************************************************************************

                      Copyright (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  File Name    : mechanism_cfg.h
  Version      : V1.0.0
  Author       : Codex
  Created Date : 2026-04-14
  Description  : 机构控制用户可调参数
  Supplement   : 集中放置机构标定值、坐标映射系数以及 KFS 取放任务参数
*******************************************************************************/

#ifndef MECHANISM_CFG_H
#define MECHANISM_CFG_H

#ifdef __cplusplus
extern "C" {
#endif

/* 真空泵继电器有效电平，1 表示 GPIO 输出高电平时开启真空泵 */
#ifndef MECHANISM_VACUUM_PUMP_ACTIVE_LEVEL
#define MECHANISM_VACUUM_PUMP_ACTIVE_LEVEL 1U
#endif

/* 伸缩机构电机在机构控制层中的逻辑编号 */
#define MECHANISM_TELESCOPE_MOTOR_INDEX 0U
/* 龙门 A 电机在机构控制层中的逻辑编号 */
#define MECHANISM_GANTRY_MOTOR_A_INDEX  1U
/* 龙门 B 电机在机构控制层中的逻辑编号 */
#define MECHANISM_GANTRY_MOTOR_B_INDEX  2U
/* 旋转机构 A 侧 DM 电机在机构控制层中的逻辑编号 */
#define MECHANISM_ROTATE_MOTOR_A_INDEX  3U
/* 旋转机构 B 侧 DM 电机在机构控制层中的逻辑编号 */
#define MECHANISM_ROTATE_MOTOR_B_INDEX  4U

/* 伸缩机构允许的最小位置，单位为机构侧弧度 */
#ifndef MECHANISM_TELESCOPE_MIN_POS_RAD
#define MECHANISM_TELESCOPE_MIN_POS_RAD 0.0f
#endif

/* 伸缩机构允许的最大位置，单位为机构侧弧度 */
#ifndef MECHANISM_TELESCOPE_MAX_POS_RAD
#define MECHANISM_TELESCOPE_MAX_POS_RAD 13.89f
#endif

/* 伸缩机构回零时的目标位置，单位为机构侧弧度 */
#ifndef MECHANISM_TELESCOPE_HOME_POS_RAD
#define MECHANISM_TELESCOPE_HOME_POS_RAD 0.0f
#endif

/* 伸缩机构伸到最外侧时的目标位置，单位为机构侧弧度 */
#ifndef MECHANISM_TELESCOPE_END_POS_RAD
#define MECHANISM_TELESCOPE_END_POS_RAD 14.1f
#endif

/* 龙门机构允许的最小位置，单位为机构侧弧度 */
#ifndef MECHANISM_GANTRY_POS_MIN_RAD
#define MECHANISM_GANTRY_POS_MIN_RAD 0.0f
#endif

/* 龙门机构允许的最大位置，单位为机构侧弧度 */
#ifndef MECHANISM_GANTRY_POS_MAX_RAD
#define MECHANISM_GANTRY_POS_MAX_RAD (13.4f)
#endif

/* 龙门机构在机构坐标系中的零点位置 */
#ifndef MECHANISM_GANTRY_ZERO_POS_RAD
#define MECHANISM_GANTRY_ZERO_POS_RAD 0.0f
#endif

/* 龙门 A 电机原始反馈角换算到机构坐标前的零位偏置 */
#ifndef MECHANISM_GANTRY_MOTOR_A_ZERO_RAD
#define MECHANISM_GANTRY_MOTOR_A_ZERO_RAD 0.0f
#endif

/* 龙门 B 电机原始反馈角换算到机构坐标前的零位偏置 */
#ifndef MECHANISM_GANTRY_MOTOR_B_ZERO_RAD
#define MECHANISM_GANTRY_MOTOR_B_ZERO_RAD 0.0f
#endif

/* 龙门 A 电机方向符号，1 表示电机正方向与机构正方向一致 */
#ifndef MECHANISM_GANTRY_MOTOR_A_DIR_SIGN
#define MECHANISM_GANTRY_MOTOR_A_DIR_SIGN 1.0f
#endif

/* 龙门 B 电机方向符号，-1 表示电机正方向与机构正方向相反 */
#ifndef MECHANISM_GANTRY_MOTOR_B_DIR_SIGN
#define MECHANISM_GANTRY_MOTOR_B_DIR_SIGN -1.0f
#endif

/* 龙门双电机位置同步补偿比例系数 */
#ifndef MECHANISM_GANTRY_SYNC_KP
#define MECHANISM_GANTRY_SYNC_KP 0.2f
#endif

/* 龙门双电机速度同步补偿比例系数 */
#ifndef MECHANISM_GANTRY_SYNC_VEL_KP
#define MECHANISM_GANTRY_SYNC_VEL_KP 0.02f
#endif

/* 龙门同步补偿量上限，单位为机构侧弧度 */
#ifndef MECHANISM_GANTRY_SYNC_MAX_CORR_RAD
#define MECHANISM_GANTRY_SYNC_MAX_CORR_RAD 0.2f
#endif

/* 是否启用航向辅助补偿，0 表示关闭 */
#ifndef MECHANISM_GANTRY_USE_YAW_ASSIST
#define MECHANISM_GANTRY_USE_YAW_ASSIST 0
#endif

/* 航向辅助补偿的零位参考角 */
#ifndef MECHANISM_GANTRY_YAW_ZERO_RAD
#define MECHANISM_GANTRY_YAW_ZERO_RAD 0.0f
#endif

/* 航向辅助补偿比例系数 */
#ifndef MECHANISM_GANTRY_YAW_KP
#define MECHANISM_GANTRY_YAW_KP 0.0f
#endif

/* 航向辅助补偿量上限，单位为机构侧弧度 */
#ifndef MECHANISM_GANTRY_YAW_MAX_CORR_RAD
#define MECHANISM_GANTRY_YAW_MAX_CORR_RAD 0.0f
#endif



/* KFS 抓取任务中双 DM 旋转机构的命令速度，单位为 rad/s */
#ifndef KFS_ROTATE_CMD_VEL_RADPS
#define KFS_ROTATE_CMD_VEL_RADPS 0.5f
#endif

/* KFS 抓取任务中旋转机构 A 电机的初始目标角 */
#ifndef KFS_ROTATE_INIT_POS_A_RAD
#define KFS_ROTATE_INIT_POS_A_RAD (-1.44f)
#endif

/* KFS 抓取任务中旋转机构 A 电机的放置目标角 */
#ifndef KFS_ROTATE_END_POS_A_RAD
#define KFS_ROTATE_END_POS_A_RAD  (-4.55f)
#endif

/* KFS 抓取任务中旋转机构 B 电机的初始目标角 */
#ifndef KFS_ROTATE_INIT_POS_B_RAD
#define KFS_ROTATE_INIT_POS_B_RAD (-1.72f)
#endif

/* KFS 抓取任务中旋转机构 B 电机的放置目标角 */
#ifndef KFS_ROTATE_END_POS_B_RAD
#define KFS_ROTATE_END_POS_B_RAD 1.37f
#endif

/* KFS 抓取任务中双 DM 旋转机构的到位判定窗口，单位为弧度 */
#ifndef KFS_ROTATE_ARRIVE_OFFSET_RAD
#define KFS_ROTATE_ARRIVE_OFFSET_RAD 0.01f
#endif




/* KFS 抓取任务中龙门机构的到位判定窗口，单位为弧度 */
#ifndef KFS_GANTRY_ARRIVE_OFFSET_RAD
#define KFS_GANTRY_ARRIVE_OFFSET_RAD 0.5f
#endif

/* KFS 抓取任务中龙门双电机同步误差允许值，单位为弧度 */
#ifndef KFS_GANTRY_SYNC_TOL_RAD
#define KFS_GANTRY_SYNC_TOL_RAD 0.5f
#endif

/* KFS 抓取任务中伸缩机构的到位判定窗口，单位为弧度 */
#ifndef KFS_TELESCOPE_ARRIVE_OFFSET_RAD
#define KFS_TELESCOPE_ARRIVE_OFFSET_RAD 0.5f
#endif



/* KFS 抓取任务中是否启用第一抓自动测试触发，1 表示启用 */
#ifndef KFS_FIRST_PICK_TEST_MODE
#define KFS_FIRST_PICK_TEST_MODE 1U
#endif

/* KFS 抓取任务中第二抓自动启动测试延时，单位为毫秒 */
#ifndef KFS_SECOND_PICK_TEST_DELAY_MS
#define KFS_SECOND_PICK_TEST_DELAY_MS 1000U
#endif

/* KFS 抓取任务中真空吸附确认测试超时，单位为毫秒 */
#ifndef KFS_VACUUM_ATTACHED_TEST_DELAY_MS
#define KFS_VACUUM_ATTACHED_TEST_DELAY_MS 2000U
#endif

/* KFS 抓取任务中关闭真空泵后的释放等待时间，单位为毫秒 */
#ifndef KFS_VACUUM_TEST_DELAY_MS
#define KFS_VACUUM_TEST_DELAY_MS 3000U
#endif



/* KFS 放置任务中是否启用第一次放置自动测试触发，1 表示启用 */
#ifndef KFS_PLACE_FIRST_TEST_MODE
#define KFS_PLACE_FIRST_TEST_MODE 1U
#endif

/* KFS 放置任务中是否启用第二次放置自动测试触发，1 表示启用 */
#ifndef KFS_PLACE_SECOND_TEST_MODE
#define KFS_PLACE_SECOND_TEST_MODE 1U
#endif

/* KFS 放置任务中是否启用释放动作自动测试触发，1 表示启用 */
#ifndef KFS_PLACE_RELEASE_TEST_MODE
#define KFS_PLACE_RELEASE_TEST_MODE 1U
#endif

/* KFS 放置任务中自动测试信号统一延时，单位为毫秒 */
#ifndef KFS_PLACE_TEST_SIGNAL_DELAY_MS
#define KFS_PLACE_TEST_SIGNAL_DELAY_MS 1000U
#endif

/* KFS 放置任务中伸缩到中间位后等待旋转的延时，单位为毫秒 */
#ifndef KFS_PLACE_MID_ROTATE_DELAY_MS
#define KFS_PLACE_MID_ROTATE_DELAY_MS 2000U
#endif

/* KFS 放置任务中伸缩机构的到位判定窗口，单位为弧度 */
#ifndef KFS_PLACE_TELESCOPE_ARRIVE_OFFSET_RAD
#define KFS_PLACE_TELESCOPE_ARRIVE_OFFSET_RAD 0.5f
#endif


/* KFS 放置任务中伸缩机构的中间过渡目标位置，单位为弧度 */
#ifndef KFS_PLACE_TELESCOPE_MID_POS_RAD
#define KFS_PLACE_TELESCOPE_MID_POS_RAD 3.0f
#endif

#ifdef __cplusplus
}
#endif

#endif

/******************************** 文件结束 ************************************/
