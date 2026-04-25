/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

 *******************************************************************************
  文 件 名: transport_interface.h
  版 本 号: 1.0.0
  作    者: Xuan
  生成日期: 2026-02-11
  功能描述: 传输层接口定义
  补    充: 协议版本 2.0.0

*******************************************************************************/

#ifndef TRANSPORT_INTERFACE_H
#define TRANSPORT_INTERFACE_H

#include <stdint.h>
#include <stdbool.h>

#define MCU_COMM_TRANSPORT_USB 0
#define MCU_COMM_TRANSPORT_CAN 1

#ifndef MCU_COMM_DEFAULT_TRANSPORT
#define MCU_COMM_DEFAULT_TRANSPORT MCU_COMM_TRANSPORT_CAN
#endif

/*******************************************************************************
 * @brief  Transport Interface Structure
 ******************************************************************************/
typedef struct
{
    int (*init)(void);
    int (*send)(uint8_t* data, uint16_t len);
    int (*receive)(uint8_t* buffer, uint16_t len);
    bool (*rx_overflowed)(void);
    void (*clear_rx_overflow)(void);
} Transport_interface_t;

#endif /* TRANSPORT_INTERFACE_H */

/******************************** 文件结束 ************************************/
