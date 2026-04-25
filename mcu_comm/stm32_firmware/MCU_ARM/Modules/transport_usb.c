/**
 * @file transport_usb.c
 * @brief USB传输层实现（自动生成）
 * 
 * 该文件由代码生成器自动生成，请勿手动修改。
 * 协议版本: 2.0.0
 */

#include "transport_usb.h"
#include <string.h>

/* ============================================================================ */
/*                              配置宏                                          */
/* ============================================================================ */

#define USB_RX_BUFFER_SIZE  512
#define USB_TX_BUFFER_SIZE  512

/* ============================================================================ */
/*                              私有变量                                        */
/* ============================================================================ */

static uint8_t rx_buffer[USB_RX_BUFFER_SIZE];
static volatile uint16_t rx_head = 0;
static volatile uint16_t rx_tail = 0;

static uint8_t tx_buffer[USB_TX_BUFFER_SIZE];
static bool is_initialized = false;
static bool is_connected_flag = false;

/* ============================================================================ */
/*                              外部函数声明（BSP层）                           */
/* ============================================================================ */

/* 这些函数需要由BSP层实现 */
extern bool bsp_usb_init(void);
extern bool bsp_usb_deinit(void);
extern bool bsp_usb_transmit(const uint8_t* data, uint16_t len);
extern uint32_t bsp_get_tick_ms(void);

/* ============================================================================ */
/*                              内部函数                                        */
/* ============================================================================ */

static bool usb_init(void) {
    if (is_initialized) {
        return true;
    }
    
    rx_head = 0;
    rx_tail = 0;
    is_initialized = bsp_usb_init();
    is_connected_flag = is_initialized;
    
    return is_initialized;
}

static bool usb_deinit(void) {
    is_initialized = false;
    is_connected_flag = false;
    return bsp_usb_deinit();
}

static bool usb_send(const uint8_t* data, uint16_t len) {
    if (!is_initialized || data == NULL || len == 0) {
        return false;
    }
    
    return bsp_usb_transmit(data, len);
}

static uint16_t usb_receive(uint8_t* buffer, uint16_t len) {
    if (!is_initialized || buffer == NULL || len == 0) {
        return 0;
    }
    
    uint16_t received = 0;
    
    /* 从环形缓冲区读取数据 */
    while (received < len && rx_head != rx_tail) {
        buffer[received++] = rx_buffer[rx_tail];
        rx_tail = (rx_tail + 1) % USB_RX_BUFFER_SIZE;
    }
    
    return received;
}

static bool usb_is_connected(void) {
    return is_connected_flag;
}

static uint32_t usb_get_time_ms(void) {
    return bsp_get_tick_ms();
}

/* ============================================================================ */
/*                              接口实例                                        */
/* ============================================================================ */

static const transport_interface_t usb_interface = {
    .init = usb_init,
    .deinit = usb_deinit,
    .send = usb_send,
    .receive = usb_receive,
    .is_connected = usb_is_connected,
    .get_time_ms = usb_get_time_ms
};

/* ============================================================================ */
/*                              接口函数                                        */
/* ============================================================================ */

const transport_interface_t* transport_usb_get_interface(void) {
    return &usb_interface;
}

void transport_usb_rx_callback(const uint8_t* data, uint16_t len) {
    if (data == NULL || len == 0) {
        return;
    }
    
    /* 将数据写入环形缓冲区 */
    for (uint16_t i = 0; i < len; i++) {
        uint16_t next_head = (rx_head + 1) % USB_RX_BUFFER_SIZE;
        if (next_head != rx_tail) {
            rx_buffer[rx_head] = data[i];
            rx_head = next_head;
        }
        /* 缓冲区满时丢弃数据 */
    }
    
    is_connected_flag = true;
}
