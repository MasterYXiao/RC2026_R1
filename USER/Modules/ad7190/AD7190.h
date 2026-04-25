/*******************************************************************************

                      版权所有 (C), 2023-2024, NCU_Roboteam

 *******************************************************************************
  文 件 名: AD7190.h
  版 本 号: V20240330.1
  作    者: 巢奖文
  生成日期: 2024年3月30日
  功能描述: AD7190模数转换模块函数库
  补    充: 本文件函数为移植官方程序，故与其他函数库文件编写风格不同

*******************************************************************************/

/****************************头文件开头必备内容********************************/
#ifndef _AD7190_H
#define _AD7190_H

/********************************包含头文件************************************/
#include "spi.h"
#include "main.h"
/*******************************文件内宏定义***********************************/
/*
1：零点电压测试模式   0：正常电压采集模式
零点电压测试用于获取得到0V（即短路）输入时的偏置电压
AD转换值。根据电路设计把运放输出端电压偏置0.2V左右
（即模拟量经过运放后实现了“放大倍数+电压偏置”功能）
这样可以解决运放零点漂移问题。
*/
#define ZERO_MODE               0

/*放大倍数=R2/R1=2000/6800倍*/
/*6.8k 运放输入端电阻*/
#define OPA_RES_R1              6800

/*2k 运放反馈电阻*/
#define OPA_RES_R2              2000

/*参考电压（放大1000倍）*/
#define REFERENCE_VOLTAGE       3297

/*输入1偏置电压，即把IN1和GND短接时AD7190转换结 14664D果*/
#define BIAS_VOLTAGE_IN1        0xFB036

/*输入2偏置电压，即把IN2和GND短接时AD7190转换结果*/
#define BIAS_VOLTAGE_IN2        0xF9DB3

/*输入3偏置电压，即把IN3和GND短接时AD7190转换结果*/
#define BIAS_VOLTAGE_IN3        0xFA622

/*输入4偏置电压，即把IN4和GND短接时AD7190转换结果*/
#define BIAS_VOLTAGE_IN4        0xF920E

#define hspi_AD7190             hspi4

#define AD7190_SPIx                 SPI4
#define AD7190_SPIx_CLK_ENABLE()    __HAL_RCC_SPI1_CLK_ENABLE()
#define AD7190_GPIO_CLK_ENABLE()   {__HAL_RCC_GPIOA_CLK_ENABLE();__HAL_RCC_GPIOC_CLK_ENABLE();__HAL_RCC_GPIOB_CLK_ENABLE();}
//#define AD7190_CS_Pin              GPIO_PIN_4
//#define AD7190_CS_GPIO_Port        GPIOE
//#define AD7190_SCK_Pin             GPIO_PIN_5
//#define AD7190_SCK_GPIO_Port       GPIOA
//#define AD7190_MISO_Pin            GPIO_PIN_5
//#define AD7190_MISO_GPIO_Port      GPIOB
//#define AD7190_MOSI_Pin            GPIO_PIN_5
//#define AD7190_MOSI_GPIO_Port      GPIOB

#define AD7190_CS_Pin              GPIO_PIN_4
#define AD7190_CS_GPIO_Port        GPIOE
#define AD7190_SCK_Pin             GPIO_PIN_12
#define AD7190_SCK_GPIO_Port       GPIOE
#define AD7190_MISO_Pin            GPIO_PIN_6
#define AD7190_MISO_GPIO_Port      GPIOE
#define AD7190_MOSI_Pin            GPIO_PIN_6
#define AD7190_MOSI_GPIO_Port      GPIOE


#define AD7190_CS_ENABLE()         HAL_GPIO_WritePin(AD7190_CS_GPIO_Port,AD7190_CS_Pin,GPIO_PIN_RESET)
#define AD7190_CS_DISABLE()        HAL_GPIO_WritePin(AD7190_CS_GPIO_Port,AD7190_CS_Pin,GPIO_PIN_SET)

/* AD7190 GPIO */
#define AD7190_RDY_STATE       (AD7190_MISO_GPIO_Port->IDR & AD7190_MISO_Pin)

/* AD7190 Register Map */
#define AD7190_REG_COMM         0 // Communications Register (WO, 8-bit) 
#define AD7190_REG_STAT         0 // Status Register         (RO, 8-bit) 
#define AD7190_REG_MODE         1 // Mode Register           (RW, 24-bit) 
#define AD7190_REG_CONF         2 // Configuration Register  (RW, 24-bit)
#define AD7190_REG_DATA         3 // Data Register           (RO, 24/32-bit) 
#define AD7190_REG_ID           4 // ID Register             (RO, 8-bit) 
#define AD7190_REG_GPOCON       5 // GPOCON Register         (RW, 8-bit) 
#define AD7190_REG_OFFSET       6 // Offset Register         (RW, 24-bit) 
#define AD7190_REG_FULLSCALE    7 // Full-Scale Register     (RW, 24-bit)

/* Communications Register Bit Designations (AD7190_REG_COMM) */
#define AD7190_COMM_WEN         (1 << 7)           // Write Enable. 
#define AD7190_COMM_WRITE       (0 << 6)           // Write Operation.
#define AD7190_COMM_READ        (1 << 6)           // Read Operation. 
#define AD7190_COMM_ADDR(x)     (((x) & 0x7) << 3) // Register Address. 
#define AD7190_COMM_CREAD       (1 << 2)           // Continuous Read of Data Register.

/* Status Register Bit Designations (AD7190_REG_STAT) */
#define AD7190_STAT_RDY         (1 << 7) // Ready.
#define AD7190_STAT_ERR         (1 << 6) // ADC error bit.
#define AD7190_STAT_NOREF       (1 << 5) // Error no external reference. 
#define AD7190_STAT_PARITY      (1 << 4) // Parity check of the data register. 
#define AD7190_STAT_CH2         (1 << 2) // Channel 2. 
#define AD7190_STAT_CH1         (1 << 1) // Channel 1. 
#define AD7190_STAT_CH0         (1 << 0) // Channel 0. 

/* Mode Register Bit Designations (AD7190_REG_MODE) */
#define AD7190_MODE_SEL(x)      (((x) & 0x7) << 21) // Operation Mode Select.
#define AD7190_MODE_DAT_STA     (1 << 20)           // Status Register transmission.
#define AD7190_MODE_CLKSRC(x)   (((x) & 0x3) << 18)  // Clock Source Select.
#define AD7190_MODE_SINC3       (1 << 15)           // SINC3 Filter Select.
#define AD7190_MODE_ENPAR       (1 << 13)           // Parity Enable.
#define AD7190_MODE_SCYCLE      (1 << 11)           // Single cycle conversion.
#define AD7190_MODE_REJ60       (1 << 10)           // 50/60Hz notch filter.
#define AD7190_MODE_RATE(x)     ((x) & 0x3FF)       // Filter Update Rate Select.

/* Mode Register: AD7190_MODE_SEL(x) options */
#define AD7190_MODE_CONT                0 // Continuous Conversion Mode.
#define AD7190_MODE_SINGLE              1 // Single Conversion Mode.
#define AD7190_MODE_IDLE                2 // Idle Mode.
#define AD7190_MODE_PWRDN               3 // Power-Down Mode.
#define AD7190_MODE_CAL_INT_ZERO        4 // Internal Zero-Scale Calibration.
#define AD7190_MODE_CAL_INT_FULL        5 // Internal Full-Scale Calibration.
#define AD7190_MODE_CAL_SYS_ZERO        6 // System Zero-Scale Calibration.
#define AD7190_MODE_CAL_SYS_FULL        7 // System Full-Scale Calibration.

/* Mode Register: AD7190_MODE_CLKSRC(x) options */
#define AD7190_CLK_EXT_MCLK1_2          0 // External crystal. The external crystal
// is connected from MCLK1 to MCLK2.
#define AD7190_CLK_EXT_MCLK2            1 // External Clock applied to MCLK2 
#define AD7190_CLK_INT                  2 // Internal 4.92 MHz clock. 
// Pin MCLK2 is tristated.
#define AD7190_CLK_INT_CO               3 // Internal 4.92 MHz clock. The internal
// clock is available on MCLK2.

/* Configuration Register Bit Designations (AD7190_REG_CONF) */
#define AD7190_CONF_CHOP        (1 << 23)            // CHOP enable.
#define AD7190_CONF_REFSEL      (1 << 20)            // REFIN1/REFIN2 Reference Select.
#define AD7190_CONF_CHAN(x)     (((x) & 0xFF) << 8)  // Channel select.
#define AD7190_CONF_BURN        (1 << 7)             // Burnout current enable.
#define AD7190_CONF_REFDET      (1 << 6)             // Reference detect enable.
#define AD7190_CONF_BUF         (1 << 4)             // Buffered Mode Enable.
#define AD7190_CONF_UNIPOLAR    (1 << 3)             // Unipolar/Bipolar Enable.
#define AD7190_CONF_GAIN(x)     ((x) & 0x7)          // Gain Select.

/* Configuration Register: AD7190_CONF_CHAN(x) options */
#define AD7190_CH_AIN1P_AIN2M      0 // AIN1(+) - AIN2(-)       
#define AD7190_CH_AIN3P_AIN4M      1 // AIN3(+) - AIN4(-)       
#define AD7190_CH_TEMP_SENSOR      2 // Temperature sensor       
#define AD7190_CH_AIN2P_AIN2M      3 // AIN2(+) - AIN2(-)       
#define AD7190_CH_AIN1P_AINCOM     4 // AIN1(+) - AINCOM       
#define AD7190_CH_AIN2P_AINCOM     5 // AIN2(+) - AINCOM       
#define AD7190_CH_AIN3P_AINCOM     6 // AIN3(+) - AINCOM       
#define AD7190_CH_AIN4P_AINCOM     7 // AIN4(+) - AINCOM

/* Configuration Register: AD7190_CONF_GAIN(x) options */
//                                             ADC Input Range (5 V Reference)
#define AD7190_CONF_GAIN_1		0 // Gain 1    +-5 V
#define AD7190_CONF_GAIN_8		3 // Gain 8    +-625 mV
#define AD7190_CONF_GAIN_16		4 // Gain 16   +-312.5 mV
#define AD7190_CONF_GAIN_32		5 // Gain 32   +-156.2 mV
#define AD7190_CONF_GAIN_64		6 // Gain 64   +-78.125 mV
#define AD7190_CONF_GAIN_128	7 // Gain 128  +-39.06 mV

/* ID Register Bit Designations (AD7190_REG_ID) */
#define ID_AD7190               0x4
#define AD7190_ID_MASK          0x0F

/* GPOCON Register Bit Designations (AD7190_REG_GPOCON) */
#define AD7190_GPOCON_BPDSW     (1 << 6) // Bridge power-down switch enable
#define AD7190_GPOCON_GP32EN    (1 << 5) // Digital Output P3 and P2 enable
#define AD7190_GPOCON_GP10EN    (1 << 4) // Digital Output P1 and P0 enable
#define AD7190_GPOCON_P3DAT     (1 << 3) // P3 state
#define AD7190_GPOCON_P2DAT     (1 << 2) // P2 state
#define AD7190_GPOCON_P1DAT     (1 << 1) // P1 state
#define AD7190_GPOCON_P0DAT     (1 << 0) // P0 state

/*电压值（单位：mV）*/
extern float voltage_data[4];

/*AD7190初始化标志*/
extern int AD7190_init_flag;

/**********************************************************************
  * @ 函数名  ： AD7190_GetRegisterValue
  * @ 功能说明： 从寄存器读取数据
  * @ 参数    ： unsigned char registerAddress：寄存器地址
								 unsigned char bytesNumber：数据长度
  * @ 返回值  ： 无
  ********************************************************************/
unsigned int AD7190_GetRegisterValue(unsigned char registerAddress, unsigned char bytesNumber);

/**********************************************************************
  * @ 函数名  ： AD7190_SetRegisterValue
  * @ 功能说明： 写数据至寄存器
  * @ 参数    ： unsigned char registerAddress：寄存器地址
								 unsigned int  registerValue：写入数据
								 unsigned char bytesNumber：数据长度
  * @ 返回值  ： 无
  ********************************************************************/
void AD7190_SetRegisterValue(unsigned char registerAddress, unsigned int  registerValue, unsigned char bytesNumber);

/**********************************************************************
  * @ 函数名  ： AD7190_ChopSetting
  * @ 功能说明： 斩波使能
  * @ 参数    ： unsigned char chop：1：使能斩波功能
																		 0：失能斩波功能
  * @ 返回值  ： 无
  ********************************************************************/
void AD7190_ChopSetting(unsigned char chop);

/**********************************************************************
  * @ 函数名  ： AD7190_ChannelSelect
  * @ 功能说明： 通道选择
  * @ 参数    ： unsigned short channel：通道
  * @ 返回值  ： 无
  ********************************************************************/
void AD7190_ChannelSelect(unsigned short channel);

/**********************************************************************
  * @ 函数名  ： AD7190_WaitRdyGoLow
  * @ 功能说明： 数据等待
  * @ 参数    ： 无
  * @ 返回值  ： 无
  ********************************************************************/
void AD7190_WaitRdyGoLow(void);

/**********************************************************************
  * @ 函数名  ： AD7190_Calibrate
  * @ 功能说明： 校准指定通道
  * @ 参数    ： unsigned char mode：设定模式
								 unsigned short channel：通道
  * @ 返回值  ： 无
  ********************************************************************/
void AD7190_Calibrate(unsigned char mode, unsigned char channel);

/**********************************************************************
  * @ 函数名  ： AD7190_RangeSetup
  * @ 功能说明： 极性工作模式配置
  * @ 参数    ： unsigned char polarity：0：选择双极性
																				 1：选择单极性
								 unsigned char range：ADC输入范围
  * @ 返回值  ： 无
  ********************************************************************/
void AD7190_RangeSetup(unsigned char polarity, unsigned char range);

/**********************************************************************
  * @ 函数名  ： AD7190_MultiChannelSelect
  * @ 功能说明： 通道选择
  * @ 参数    ： unsigned short channel：通道
  * @ 返回值  ： 无
  ********************************************************************/
void AD7190_MultiChannelSelect(unsigned short channel);


/**********************************************************************
  * @ 函数名  ： AD7190_SetPower
  * @ 功能说明： 电源模式选择
  * @ 参数    ： unsigned char pwrMode：0：掉电模式
																				1：空闲模式
  * @ 返回值  ： 无
  ********************************************************************/
void AD7190_SetPower(unsigned char pwrMode);

/**********************************************************************
  * @ 函数名  ： AD7190_ContinuousReadAvg
  * @ 功能说明： 连续获取转换的数据平均值
  * @ 参数    ： unsigned char sampleNumber：获取的数据个数
  * @ 返回值  ： 无
  ********************************************************************/
void AD7190_Continuous_ReadData(unsigned char cread);

/**********************************************************************
  * @ 函数名  ： ad7190_unipolar_multichannel_conf
  * @ 功能说明： 多路单端输入AD采集配置
  * @ 参数    ： 无
  * @ 返回值  ： 无
  ********************************************************************/
void ad7190_unipolar_multichannel_conf(void);

/**********************************************************************
  * @ 函数名  ： AD7190_Reset
  * @ 功能说明： 模块复位
  * @ 参数    ： 无
  * @ 返回值  ： 无
  ********************************************************************/
void AD7190_Reset(void);

/**********************************************************************
  * @ 函数名  ： AD7190_INIT
  * @ 功能说明： AD7190初始化
  * @ 参数    ： 无
  * @ 返回值  ： 无
  ********************************************************************/
void AD7190_INIT(void);

/**********************************************************************
  * @ 函数名  ： AD7190_data_analysis
  * @ 功能说明： AD7190数据解析
  * @ 参数    ： 无
  * @ 返回值  ： 无
  ********************************************************************/
	
/*spi通信接收数据存储数组*/
extern uint8_t SPI_buffer[4];

/*模块超时标志*/
extern int time_out_flag;

/*错误处理标志*/
extern int debug_flag;
void AD7190_data_analysis(void);

#endif

/******************************** 文件结束 ************************************/
