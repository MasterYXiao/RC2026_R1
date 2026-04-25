/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

 *******************************************************************************
  文 件 名: bsp_spi.h
  版 本 号: 20251103001
  作    者: NCU Roboteam
  生成日期: 2025年11月03日
  功能描述: SPI串行外设接口通信函数库头文件，提供SPI通信的基本操作接口
  补    充: 支持STM32H723芯片的SPI操作，包含SPI实例管理、数据收发、工作模式设置等功能

*******************************************************************************/

/****************************头文件开头必备内容********************************/

#ifndef BSP_SPI_H
#define BSP_SPI_H

/********************************包含头文件************************************/

#include "spi.h"
#include "stdint.h"
#include "gpio.h"

/*******************************文件内宏定义***********************************/

/*SPI设备数量定义，根据开发板引出的SPI引脚以及CubeMX中的初始化配置设定*/
#define SPI_DEVICE_CNT 4       /* 支持至多4路SPI（SPI1/SPI2/SPI3/SPI4），便于模块扩展，如AD7190使用SPI4 */
#define MX_SPI_BUS_SLAVE_CNT 4 /* 单个SPI总线上挂载的从机数目 */

/*******************************文件内结构体***********************************/

/* SPI传输接收模式枚举定义 */
typedef enum
{
    SPI_BLOCK_MODE = 0, /* 默认使用阻塞模式 */
    SPI_IT_MODE,        /* 中断模式 */
    SPI_DMA_MODE,       /* DMA模式 */
} SPI_TXRX_MODE_e;

/* SPI实例结构体定义 */
typedef struct spi_ins_temp
{
    SPI_HandleTypeDef *spi_handle;           /* SPI外设句柄 */
    GPIO_TypeDef *GPIOx;                     /* 片选信号对应的GPIO，如GPIOA,GPIOB等 */
    uint16_t cs_pin;                         /* 片选信号对应的引脚号，GPIO_PIN_1,GPIO_PIN_2等 */

    SPI_TXRX_MODE_e spi_work_mode;           /* 传输工作模式 */
    uint8_t rx_size;                         /* 本次接收的数据长度 */
    uint8_t *rx_buffer;                      /* 本次接收的数据缓冲区 */
    uint8_t CS_State;                        /* 片选信号状态，用于中断模式下的片选控制 */
    uint8_t *cs_pin_state;                   /* 片选信号状态，用于中断模式下的片选控制 */
    void (*callback)(struct spi_ins_temp *); /* 接收回调函数 */
    void *id;                                /* 模块指针 */
} SPIInstance;

/* 接收回调函数定义，包含SPI的module按照此格式构建回调函数 */
typedef void (*spi_rx_callback)(SPIInstance *);

/* SPI初始化配置结构体定义 */
typedef struct
{
    SPI_HandleTypeDef *spi_handle; /* SPI外设句柄 */
    GPIO_TypeDef *GPIOx;           /* 片选信号对应的GPIO，如GPIOA,GPIOB等 */
    uint16_t cs_pin;               /* 片选信号对应的引脚号，GPIO_PIN_1,GPIO_PIN_2等 */

    SPI_TXRX_MODE_e spi_work_mode; /* 传输工作模式 */

    spi_rx_callback callback;      /* 接收回调函数 */
    void *id;                      /* 模块指针 */
} SPI_Init_Config_s;

/*******************************全局变量声明***********************************/

/********************************自定义函数************************************/

/**********************************************************************
  * @ 函数名  ： SPIRegister
  * @ 功能说明： 注册一个SPI实例，初始化SPI配置参数
  * @ 参数    ： SPI_Init_Config_s *conf：SPI初始化配置结构体指针
  * @ 返回值  ： SPIInstance*：返回SPI实例指针，之后通过该指针操作SPI外设
  * @ 涉及变量： SPI实例数组、实例索引
  ********************************************************************/
SPIInstance *SPIRegister(SPI_Init_Config_s *conf);

/**********************************************************************
  * @ 函数名  ： SPITransmit
  * @ 功能说明： 通过SPI向对应从机发送数据
  * @ 参数    ： SPIInstance *spi_ins：SPI实例指针
  *              uint8_t *ptr_data：要发送的数据指针
  *              uint8_t len：待发送的数据长度
  * @ 返回值  ： 无
  * @ 涉及变量： 无
  ********************************************************************/
void SPITransmit(SPIInstance *spi_ins, uint8_t *ptr_data, uint8_t len);

/**********************************************************************
  * @ 函数名  ： SPIRecv
  * @ 功能说明： 通过SPI从从机获取数据
  * @ 参数    ： SPIInstance *spi_ins：SPI实例指针
  *              uint8_t *ptr_data：接收数据缓冲区首地址
  *              uint8_t len：待接收的数据长度
  * @ 返回值  ： 无
  * @ 涉及变量： 无
  * @ 注意事项： 请保证ptr_data在回调函数被调用之前仍然在作用域内
  ********************************************************************/
void SPIRecv(SPIInstance *spi_ins, uint8_t *ptr_data, uint8_t len);

/**********************************************************************
  * @ 函数名  ： SPITransRecv
  * @ 功能说明： 通过SPI利用移位寄存器同时收发数据
  * @ 参数    ： SPIInstance *spi_ins：SPI实例指针
  *              uint8_t *ptr_data_rx：接收数据地址
  *              uint8_t *ptr_data_tx：发送数据地址
  *              uint8_t len：接收和发送的数据长度
  * @ 返回值  ： 无
  * @ 涉及变量： 无
  * @ 注意事项： 请保证ptr_data_rx在回调函数被调用之前仍然在作用域内
  ********************************************************************/
void SPITransRecv(SPIInstance *spi_ins, uint8_t *ptr_data_rx, uint8_t *ptr_data_tx, uint8_t len);

/**********************************************************************
  * @ 函数名  ： SPISetMode
  * @ 功能说明： 设定SPI收发的工作模式
  * @ 参数    ： SPIInstance *spi_ins：SPI实例指针
  *              SPI_TXRX_MODE_e spi_mode：工作模式，包括阻塞模式、中断模式、DMA模式
  * @ 返回值  ： 无
  * @ 涉及变量： 无
  ********************************************************************/
void SPISetMode(SPIInstance *spi_ins, SPI_TXRX_MODE_e spi_mode);

#endif /* BSP_SPI_H */

/******************************** 文件结束 ************************************/
