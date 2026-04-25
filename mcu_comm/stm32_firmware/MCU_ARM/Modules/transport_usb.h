/**
 * @file transport_usb.h
 * @brief USB传输层头文件（自动生成）
 * 
 * 该文件由代码生成器自动生成，请勿手动修改。
 * 协议版本: 2.0.0
 */

#ifndef TRANSPORT_USB_H
#define TRANSPORT_USB_H

#include <stdint.h>
#include <stdbool.h>
#include "../transport_interface.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================ */
/*                              接口函数                                        */
/* ============================================================================ */

/**
 * @brief 获取USB传输层接口实例
 * @return 传输层接口指针
 */
const transport_interface_t* transport_usb_get_interface(void);

/**
 * @brief USB接收回调（由BSP层调用）
 * @param data 接收数据指针
 * @param len 数据长度
 */
void transport_usb_rx_callback(const uint8_t* data, uint16_t len);

#ifdef __cplusplus
}
#endif

#endif /* TRANSPORT_USB_H */
