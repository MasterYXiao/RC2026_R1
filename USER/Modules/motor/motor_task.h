/**
 * @file motor_task.h
 * @author neozng
 * @brief  对所有电机,舵机等控制任务的进一步封装,MotorControlTask()将在操作系统中按一定频率调用
 * @version beta
 * @date 2022-11-01
 * 
 * @copyright Copyright (c) 2022
 * 
 */
#ifndef MOTOR_TASK_H
#define MOTOR_TASK_H


/**
 * @brief 电机控制闭环任务,在RTOS中应该设定为1Khz运行
 *        PWM 舵机已独立为 ServoTask,不再挂在该任务中
 * 
 * @note 当前 PWM 舵机控制已独立为 ServoTask,此处仅保留其他电机控制逻辑。
 * 
 */
void MotorControlTask();

#endif // !MOTOR_TASK_H
