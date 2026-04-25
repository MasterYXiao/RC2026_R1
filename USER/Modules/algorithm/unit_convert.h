/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  文 件 名: unit_convert.h
  版 本 号: V20260406.1
  作    者: Xuan
  生成日期: 2026-04-06
  功能描述: 统一单位换算与一阶低通滤波接口
  补    充: 提供角度/速度/线速度/电流/力矩等通用物理量换算与一阶滤波

*******************************************************************************/

#ifndef UNIT_CONVERT_H
#define UNIT_CONVERT_H

/********************************包含头文件************************************/
#include <stdint.h>

/*******************************文件内结构体***********************************/
/* 一阶低通滤波器结构体，维护状态与权重 */
typedef struct
{
    float alpha;
    float y;
    uint8_t inited;
} UnitLpf1_t;

/********************************外部接口声明**********************************/
/**
 * @brief   将角度从度转换为弧度
 * @param   deg: 角度值（°）
 * @retval  弧度值（rad）
 * @todo    如后续引入双精度接口，可扩展为宏模板形式
 */
float UnitDegToRad(float deg);
/**
 * @brief   将角度从弧度转换为度
 * @param   rad: 角度值（rad）
 * @retval  角度值（°）
 * @todo    如后续引入双精度接口，可扩展为宏模板形式
 */
float UnitRadToDeg(float rad);
/**
 * @brief   将无刷电机转速从 RPM 转换为 RAD/S
 * @param   rpm: 转速（RPM）
 * @retval  转速（rad/s）
 * @todo    如后续接入更多转速单位，可集中整理换算族函数
 */
float UnitRpmToRadps(float rpm);
/**
 * @brief   将转速从 RAD/S 转换为 RPM
 * @param   radps: 转速（rad/s）
 * @retval  转速（RPM）
 * @todo    如后续接入更多转速单位，可集中整理换算族函数
 */
float UnitRadpsToRpm(float radps);
/**
 * @brief   毫米转换为米
 * @param   mm: 距离（mm）
 * @retval  距离（m）
 * @todo    如后续接入整数定点链路，可补充无浮点版本
 */
float UnitMmToM(float mm);
/**
 * @brief   米转换为毫米
 * @param   m: 距离（m）
 * @retval  距离（mm）
 * @todo    如后续接入整数定点链路，可补充无浮点版本
 */
float UnitMToMm(float m);
/**
 * @brief   毫米每秒转换为米每秒
 * @param   mmps: 线速度（mm/s）
 * @retval  线速度（m/s）
 * @todo    如后续接入更多线速度单位，可统一整理接口命名
 */
float UnitMmpsToMps(float mmps);
/**
 * @brief   米每秒转换为毫米每秒
 * @param   mps: 线速度（m/s）
 * @retval  线速度（mm/s）
 * @todo    如后续接入更多线速度单位，可统一整理接口命名
 */
float UnitMpsToMmps(float mps);
/**
 * @brief   重力加速度值转换为米每二次方秒
 * @param   g: 重力加速度倍数
 * @retval  加速度（m/s²）
 * @todo    如后续加入传感器标定链路，可增加量程校验
 */
float UnitGToMps2(float g);
/**
 * @brief   角速度从度每秒转换为弧度每秒
 * @param   dps: 角速度（°/s）
 * @retval  角速度（rad/s）
 * @todo    如后续接入更多角速度单位，可统一整理接口命名
 */
float UnitDpsToRadps(float dps);

/**
 * @brief   将转子角位置转换为输出轴弧度
 * @param   rotor_pos_rad: 转子弧度
 * @param   ratio: 减速比
 * @retval  输出轴弧度
 * @todo    如后续需要严格校验，可增加非法减速比告警
 */
float UnitRotorToOutputPosRad(float rotor_pos_rad, float ratio);
/**
 * @brief   将转子角速度转换为输出轴角速度
 * @param   rotor_vel_radps: 转子角速度（rad/s）
 * @param   ratio: 减速比
 * @retval  输出轴角速度（rad/s）
 * @todo    如后续需要严格校验，可增加非法减速比告警
 */
float UnitRotorToOutputVelRadps(float rotor_vel_radps, float ratio);
/**
 * @brief   输出轴角速度转换为车轮线速度
 * @param   out_vel_radps: 输出轴角速度（rad/s）
 * @param   wheel_radius_m: 车轮半径（m）
 * @retval  车轮线速度（m/s）
 * @todo    如后续接入轮径标定，可增加零半径保护日志
 */
float UnitOutputToWheelMps(float out_vel_radps, float wheel_radius_m);
/**
 * @brief   原始电流值转换为毫安
 * @param   raw_current: 原始 ADC 值
 * @param   cur_ma_per_raw: 每单位原始值对应毫安
 * @retval  电流（mA）
 * @todo    如后续接入不同驱动器量程，可增加来源枚举
 */
float UnitRawCurrentToMa(float raw_current, float cur_ma_per_raw);
/**
 * @brief   毫安转换为转矩
 * @param   cur_ma: 电流（mA）
 * @param   tor_nm_per_ma: 每毫安对应转矩（Nm）
 * @retval  转矩（Nm）
 * @todo    如后续接入非线性扭矩模型，可替换为查表实现
 */
float UnitCurrentMaToTorqueNm(float cur_ma, float tor_nm_per_ma);

/**
 * @brief   初始化一阶低通滤波器
 * @param   filter: 滤波器结构体
 * @param   alpha: 滤波系数（0~1）
 * @retval  无
 * @todo    如后续支持动态调参，可增加运行时参数检查
 */
void UnitLpf1Init(UnitLpf1_t* filter, float alpha);
/**
 * @brief   通过一阶低通滤波器平滑采样值
 * @param   filter: 滤波器结构体
 * @param   sample: 当前采样值
 * @retval  滤波输出值
 * @todo    如后续支持不同滤波器类型，可抽象统一滤波接口
 */
float UnitLpf1Update(UnitLpf1_t* filter, float sample);

#endif /* UNIT_CONVERT_H */
