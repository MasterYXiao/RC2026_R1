/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

 *******************************************************************************
  文 件 名: bsp_spi.c
  版 本 号: 20251103001
  作    者: NCU Roboteam
  生成日期: 2025年11月03日
  功能描述: SPI串行外设接口通信函数库，提供SPI通信的基本操作接口实现
  补    充: 支持STM32H723芯片的SPI操作，包含SPI实例管理、数据收发、工作模式设置等功能

*******************************************************************************/

/********************************包含头文件************************************/

#include "bsp_spi.h"
#include <string.h>  /* for memcpy, memset */
#include "stdlib.h"

/*******************************全局变量定义***********************************/

/********************************文件内变量************************************/

/* 所有的SPI实例保存于此，用于callback时判断中断来源 */
static SPIInstance *spi_instance[SPI_DEVICE_CNT] = {NULL};
/* 配合中断以及初始化使用的索引 */
static uint8_t idx = 0;
/* 用于判断当前SPI是否正在传输，防止多个模块同时使用一个SPI总线 (0: 正在传输, 1: 未传输) */
uint8_t SPIDeviceOnGoing[SPI_DEVICE_CNT] = {1};

/********************************自定义函数************************************/

/**********************************************************************
  * @ 函数名  ： SPIRegister
  * @ 功能说明： 注册一个SPI实例，初始化SPI配置参数
  * @ 参数    ： SPI_Init_Config_s *conf：SPI初始化配置结构体指针
  * @ 返回值  ： SPIInstance*：返回SPI实例指针，之后通过该指针操作SPI外设
  * @ 涉及变量： spi_instance数组、idx索引、SPIDeviceOnGoing状态数组
  ********************************************************************/
SPIInstance *SPIRegister(SPI_Init_Config_s *conf)
{
/***************************函数专属变量******************************/

/*检查是否超过最大实例数*/
    if (idx >= MX_SPI_BUS_SLAVE_CNT)
        while (1)
            ;
    /*动态分配内存创建SPI实例*/
    SPIInstance *instance = (SPIInstance *)malloc(sizeof(SPIInstance));
    /*清零内存空间*/
    memset(instance, 0, sizeof(SPIInstance));

    /*配置SPI实例参数*/
    instance->spi_handle = conf->spi_handle;
    instance->GPIOx = conf->GPIOx;
    instance->cs_pin = conf->cs_pin;
    instance->spi_work_mode = conf->spi_work_mode;
    instance->callback = conf->callback;
    instance->id = conf->id;
    /*根据SPI外设实例设置片选状态指针*/
    if (instance->spi_handle->Instance == SPI1)
    {
        instance->cs_pin_state = &SPIDeviceOnGoing[0];
    }
    else if (instance->spi_handle->Instance == SPI2)
    {
        instance->cs_pin_state = &SPIDeviceOnGoing[1];
    }
#ifdef SPI3
    else if (instance->spi_handle->Instance == SPI3)
    {
        instance->cs_pin_state = &SPIDeviceOnGoing[2];
    }
#endif
#ifdef SPI4
    else if (instance->spi_handle->Instance == SPI4)
    {
        instance->cs_pin_state = &SPIDeviceOnGoing[3];
    }
#endif
    else
    {
        /*不支持的SPI外设实例，进入死循环*/
        while (1)
            ;
    }
    /*将实例保存到数组中并递增索引*/
    spi_instance[idx++] = instance;
    return instance;
}

/**********************************************************************
  * @ 函数名  ： SPITransmit
  * @ 功能说明： 通过SPI向对应从机发送数据
  * @ 参数    ： SPIInstance *spi_ins：SPI实例指针
  *              uint8_t *ptr_data：要发送的数据指针
  *              uint8_t len：待发送的数据长度
  * @ 返回值  ： 无
  * @ 涉及变量： 无
  ********************************************************************/
void SPITransmit(SPIInstance *spi_ins, uint8_t *ptr_data, uint8_t len)
{
/***************************函数专属变量******************************/

/*拉低片选，开始传输（选中从机）*/
    HAL_GPIO_WritePin(spi_ins->GPIOx, spi_ins->cs_pin, GPIO_PIN_RESET);
    /*根据工作模式选择相应的传输方式*/
    switch (spi_ins->spi_work_mode)
    {
    case SPI_DMA_MODE:
        /*DMA模式传输*/
        HAL_SPI_Transmit_DMA(spi_ins->spi_handle, ptr_data, len);
        break;
    case SPI_IT_MODE:
        /*中断模式传输*/
        HAL_SPI_Transmit_IT(spi_ins->spi_handle, ptr_data, len);
        break;
    case SPI_BLOCK_MODE:
        /*阻塞模式传输，默认1000ms超时*/
        HAL_SPI_Transmit(spi_ins->spi_handle, ptr_data, len, 1000);
        /*阻塞模式不会调用回调函数，传输完成后直接拉高片选结束*/
        HAL_GPIO_WritePin(spi_ins->GPIOx, spi_ins->cs_pin, GPIO_PIN_SET);
        break;
    default:
        /*错误的工作模式，进入死循环*/
        while (1)
            ;
        break;
    }
}

/**********************************************************************
  * @ 函数名  ： SPIRecv
  * @ 功能说明： 通过SPI从从机获取数据
  * @ 参数    ： SPIInstance *spi_ins：SPI实例指针
  *              uint8_t *ptr_data：接收数据缓冲区首地址
  *              uint8_t len：待接收的数据长度
  * @ 返回值  ： 无
  * @ 涉及变量： 无
  ********************************************************************/
void SPIRecv(SPIInstance *spi_ins, uint8_t *ptr_data, uint8_t len)
{
/***************************函数专属变量******************************/

    /*保存接收参数，用于稍后回调使用*/
    spi_ins->rx_size = len;
    spi_ins->rx_buffer = ptr_data;
    /*拉低片选，开始传输*/
    HAL_GPIO_WritePin(spi_ins->GPIOx, spi_ins->cs_pin, GPIO_PIN_RESET);
    /*根据工作模式选择相应的接收方式*/
    switch (spi_ins->spi_work_mode)
    {
    case SPI_DMA_MODE:
        /*DMA模式接收*/
        HAL_SPI_Receive_DMA(spi_ins->spi_handle, ptr_data, len);
        break;
    case SPI_IT_MODE:
        /*中断模式接收*/
        HAL_SPI_Receive_IT(spi_ins->spi_handle, ptr_data, len);
        break;
    case SPI_BLOCK_MODE:
        /*阻塞模式接收，默认1000ms超时*/
        HAL_SPI_Receive(spi_ins->spi_handle, ptr_data, len, 1000);
        /*阻塞模式不会调用回调函数，传输完成后直接拉高片选结束*/
        HAL_GPIO_WritePin(spi_ins->GPIOx, spi_ins->cs_pin, GPIO_PIN_SET);
        break;
    default:
        /*错误的工作模式，进入死循环*/
        while (1)
            ;
        break;
    }
}

/**********************************************************************
  * @ 函数名  ： SPITransRecv
  * @ 功能说明： 通过SPI利用移位寄存器同时收发数据
  * @ 参数    ： SPIInstance *spi_ins：SPI实例指针
  *              uint8_t *ptr_data_rx：接收数据地址
  *              uint8_t *ptr_data_tx：发送数据地址
  *              uint8_t len：接收和发送的数据长度
  * @ 返回值  ： 无
  * @ 涉及变量： SPIDeviceOnGoing状态数组
  ********************************************************************/
void SPITransRecv(SPIInstance *spi_ins, uint8_t *ptr_data_rx, uint8_t *ptr_data_tx, uint8_t len)
{
/***************************函数专属变量******************************/

/*保存接收参数，用于稍后回调使用*/
    spi_ins->rx_size = len;
    spi_ins->rx_buffer = ptr_data_rx;
    /*等待上一次传输完成*/
    if (spi_ins->spi_handle->Instance == SPI1)
    {
        while (!SPIDeviceOnGoing[0])
        {
        };
    }
    else if (spi_ins->spi_handle->Instance == SPI2)
    {
        while (!SPIDeviceOnGoing[1])
        {
        };
    }
#ifdef SPI3
    else if (spi_ins->spi_handle->Instance == SPI3)
    {
        while (!SPIDeviceOnGoing[2])
        {
        };
    }
#endif
#ifdef SPI4
    else if (spi_ins->spi_handle->Instance == SPI4)
    {
        while (!SPIDeviceOnGoing[3])
        {
        };
    }
#endif
    /*拉低片选，开始传输*/
    HAL_GPIO_WritePin(spi_ins->GPIOx, spi_ins->cs_pin, GPIO_PIN_RESET);
    /*更新片选状态*/
    *spi_ins->cs_pin_state =
        spi_ins->CS_State =
            HAL_GPIO_ReadPin(spi_ins->GPIOx, spi_ins->cs_pin);
    /*根据工作模式选择相应的收发方式*/
    switch (spi_ins->spi_work_mode)
    {
    case SPI_DMA_MODE:
        /*DMA模式同时收发*/
        HAL_SPI_TransmitReceive_DMA(spi_ins->spi_handle, ptr_data_tx, ptr_data_rx, len);
        break;
    case SPI_IT_MODE:
        /*中断模式同时收发*/
        HAL_SPI_TransmitReceive_IT(spi_ins->spi_handle, ptr_data_tx, ptr_data_rx, len);
        break;
    case SPI_BLOCK_MODE:
        /*阻塞模式同时收发，默认1000ms超时*/
        HAL_SPI_TransmitReceive(spi_ins->spi_handle, ptr_data_tx, ptr_data_rx, len, 1000);
        /*阻塞模式不会调用回调函数，传输完成后直接拉高片选结束*/
        HAL_GPIO_WritePin(spi_ins->GPIOx, spi_ins->cs_pin, GPIO_PIN_SET);
        /*更新片选状态*/
        *spi_ins->cs_pin_state =
            spi_ins->CS_State =
                HAL_GPIO_ReadPin(spi_ins->GPIOx, spi_ins->cs_pin);
        break;
    default:
        /*错误的工作模式，进入死循环*/
        while (1)
            ;
        break;
    }
}

/**********************************************************************
  * @ 函数名  ： SPISetMode
  * @ 功能说明： 设定SPI收发的工作模式
  * @ 参数    ： SPIInstance *spi_ins：SPI实例指针
  *              SPI_TXRX_MODE_e spi_mode：工作模式，包括阻塞模式、中断模式、DMA模式
  * @ 返回值  ： 无
  * @ 涉及变量： 无
  ********************************************************************/
void SPISetMode(SPIInstance *spi_ins, SPI_TXRX_MODE_e spi_mode)
{
/***************************函数专属变量******************************/

/*检查工作模式是否有效*/
    if (spi_mode != SPI_DMA_MODE && spi_mode != SPI_IT_MODE && spi_mode != SPI_BLOCK_MODE)
        while (1)
            ;

    /*如果模式发生变化，则更新工作模式*/
    if (spi_ins->spi_work_mode != spi_mode)
    {
        spi_ins->spi_work_mode = spi_mode;
    }
}

/**********************************************************************
  * @ 函数名  ： HAL_SPI_RxCpltCallback
  * @ 功能说明： SPI接收完成回调函数，当SPI接收完成时调用此函数进行协议解析或数据处理
  * @ 参数    ： SPI_HandleTypeDef *hspi：HAL库SPI参数结构体
  * @ 返回值  ： 无
  * @ 涉及变量： spi_instance数组、idx索引
  ********************************************************************/
void HAL_SPI_RxCpltCallback(SPI_HandleTypeDef *hspi)
{
/***************************函数专属变量******************************/

/*遍历所有SPI实例，查找对应的实例*/
    for (size_t i = 0; i < idx; i++)
    {
        /*如果是当前SPI硬件发出的complete，且cs_pin为低电平（说明正在传输），则尝试调用回调函数*/
        if (spi_instance[i]->spi_handle == hspi &&
            HAL_GPIO_ReadPin(spi_instance[i]->GPIOx, spi_instance[i]->cs_pin) == GPIO_PIN_RESET)
        {
            /*先拉高片选，结束传输*/
            HAL_GPIO_WritePin(spi_instance[i]->GPIOx, spi_instance[i]->cs_pin, GPIO_PIN_SET);
            /*更新片选状态*/
            *spi_instance[i]->cs_pin_state =
                spi_instance[i]->CS_State =
                    HAL_GPIO_ReadPin(spi_instance[i]->GPIOx, spi_instance[i]->cs_pin);
            /*如果回调函数不为空，则调用回调函数*/
            if (spi_instance[i]->callback != NULL)
                spi_instance[i]->callback(spi_instance[i]);
            return;
        }
    }
}

/**********************************************************************
  * @ 函数名  ： HAL_SPI_TxRxCpltCallback
  * @ 功能说明： SPI收发完成回调函数，这是对HAL库的__weak函数的重写，传输使用IT或DMA模式时调用
  * @ 参数    ： SPI_HandleTypeDef *hspi：HAL库SPI参数结构体
  * @ 返回值  ： 无
  * @ 涉及变量： 无
  ********************************************************************/
void HAL_SPI_TxRxCpltCallback(SPI_HandleTypeDef *hspi)
{
/***************************函数专属变量******************************/

/*直接调用接收完成的回调函数*/
    HAL_SPI_RxCpltCallback(hspi);
}

/******************************** 文件结束 ************************************/
