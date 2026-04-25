/**
 * @file transport_interface.h
 * @brief 传输层接口定义（自动生成）
 * 
 * 该文件由代码生成器自动生成，请勿手动修改。
 * 协议版本: 2.0.0
 */

#ifndef TRANSPORT_INTERFACE_H
#define TRANSPORT_INTERFACE_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================ */
/*                              传输层接口结构体                                */
/* ============================================================================ */

/**
 * @brief 传输层接口
 * 
 * 定义了传输层必须实现的函数指针，用于抽象不同的物理传输介质
 * （如USB、UART、CAN等）
 */
typedef struct {
    /**
     * @brief 初始化传输层
     * @return true表示成功
     */
    bool (*init)(void);
    
    /**
     * @brief 反初始化传输层
     * @return true表示成功
     */
    bool (*deinit)(void);
    
    /**
     * @brief 发送数据
     * @param data 数据指针
     * @param len 数据长度
     * @return true表示成功
     */
    bool (*send)(const uint8_t* data, uint16_t len);
    
    /**
     * @brief 接收数据
     * @param buffer 接收缓冲区
     * @param len 缓冲区大小
     * @return 实际接收到的字节数
     */
    uint16_t (*receive)(uint8_t* buffer, uint16_t len);
    
    /**
     * @brief 检查是否已连接
     * @return true表示已连接
     */
    bool (*is_connected)(void);
    
    /**
     * @brief 获取当前时间（毫秒）
     * @return 毫秒时间戳
     */
    uint32_t (*get_time_ms)(void);
} transport_interface_t;

#ifdef __cplusplus
}
#endif

#endif /* TRANSPORT_INTERFACE_H */
