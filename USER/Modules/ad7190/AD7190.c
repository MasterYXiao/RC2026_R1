/*******************************************************************************

                      版权所有 (C), 2023-2024, NCU_Roboteam

 *******************************************************************************
  文 件 名: AD7190.c
  版 本 号: V20240330.1
  作    者: 巢奖文
  生成日期: 2024年3月30日
  功能描述: AD7190模数转换模块函数库
  补    充: 本文件函数为移植官方程序，故与其他函数库文件编写风格不同

*******************************************************************************/

/********************************包含头文件************************************/
#include "AD7190.h"
#include "bsp_spi.h"
#include <string.h>

/********************************文件内变量************************************/
/*AD7190原始转换结果*/
int32_t ad7190_data[4];

/*零点电压的AD转换结果*/
int32_t bias_data[4] = {0};

/*电压值（单位：mV）*/
float voltage_data[4] = {0};

/*启动采集标志*/
uint8_t flag;

/*当前处理的通道*/
int8_t number;

/*AD7190初始化标志*/
int AD7190_init_flag = 0;

/* AD7190 的 BSP SPI 实例指针 */
static SPIInstance *ad7190_spi_ins = NULL;

/* 预声明：BSP SPI 接收回调 */
static void ad7190_spi_rx_callback(SPIInstance *ins);
/**********************************************************************
  * @ 函数名  ： AD7190_GetRegisterValue
  * @ 功能说明： 从寄存器读取数据
  * @ 参数    ： unsigned char registerAddress：寄存器地址
								 unsigned char bytesNumber：数据长度
  * @ 返回值  ： 无
  ********************************************************************/
unsigned int AD7190_GetRegisterValue(unsigned char registerAddress, unsigned char bytesNumber)
{
	unsigned char registerWord[4] = {0, 0, 0, 0};
	unsigned char address         = 0;
	unsigned int  buffer          = 0x0;
	unsigned char i               = 0;

    address = AD7190_COMM_READ | AD7190_COMM_ADDR(registerAddress);

    /* 使用 BSP SPI 单次事务完成命令写入与数据读取，保持单个 CS 周期 */
    uint8_t tx_buf[5] = {0};
    uint8_t rx_buf[5] = {0};
    tx_buf[0] = address;
    for (uint8_t j = 1; j < bytesNumber + 1; j++)
    {
        tx_buf[j] = 0xFF; /* dummy 时钟 */
    }
    SPITransRecv(ad7190_spi_ins, rx_buf, tx_buf, bytesNumber + 1);
    for (i = 0; i < bytesNumber; i++)
    {
        registerWord[i] = rx_buf[i + 1];
    }

	for (i = 0; i < bytesNumber; i++)
	{
		buffer = (buffer << 8) + registerWord[i];
	}

	return buffer;
}

/**********************************************************************
  * @ 函数名  ： AD7190_SetRegisterValue
  * @ 功能说明： 写数据至寄存器
  * @ 参数    ： unsigned char registerAddress：寄存器地址
								 unsigned int  registerValue：写入数据
								 unsigned char bytesNumber：数据长度
  * @ 返回值  ： 无
  ********************************************************************/
void AD7190_SetRegisterValue(unsigned char registerAddress, unsigned int  registerValue, unsigned char bytesNumber)
{
	unsigned char writeCommand[5] = {0, 0, 0, 0, 0};
	unsigned char *dataPointer    = (unsigned char *)&registerValue;
	unsigned char bytesNr         = bytesNumber;

	writeCommand[0] = AD7190_COMM_WRITE | AD7190_COMM_ADDR(registerAddress);

	while (bytesNr > 0)
	{
		writeCommand[bytesNr] = *dataPointer;
		dataPointer ++;
		bytesNr --;
	}

    /* 使用 BSP SPI 发送寄存器写入命令（阻塞模式，自动释放片选） */
    SPITransmit(ad7190_spi_ins, writeCommand, bytesNumber + 1);
}

/**********************************************************************
  * @ 函数名  ： AD7190_ChopSetting
  * @ 功能说明： 斩波使能
  * @ 参数    ： unsigned char chop：1：使能斩波功能
																		 0：失能斩波功能
  * @ 返回值  ： 无
  ********************************************************************/
void AD7190_ChopSetting(unsigned char chop)
{
	unsigned int oldRegValue = 0x0;
	unsigned int newRegValue = 0x0;

	oldRegValue = AD7190_GetRegisterValue(AD7190_REG_CONF, 3);

	if (chop == 1)
	{
		newRegValue = oldRegValue | AD7190_CONF_CHOP;
	}
	else
	{
		newRegValue = oldRegValue & (~AD7190_CONF_CHOP);
	}

	AD7190_SetRegisterValue(AD7190_REG_CONF, newRegValue, 3);
}

/**********************************************************************
  * @ 函数名  ： AD7190_ChannelSelect
  * @ 功能说明： 通道选择
  * @ 参数    ： unsigned short channel：通道
  * @ 返回值  ： 无
  ********************************************************************/
void AD7190_ChannelSelect(unsigned short channel)
{
	unsigned int oldRegValue = 0x0;
	unsigned int newRegValue = 0x0;

	oldRegValue = AD7190_GetRegisterValue(AD7190_REG_CONF, 3);
	oldRegValue &= ~(AD7190_CONF_CHAN(0xFF));
	newRegValue = oldRegValue | AD7190_CONF_CHAN(1 << channel);
	AD7190_SetRegisterValue(AD7190_REG_CONF, newRegValue, 3);
}

/**********************************************************************
  * @ 函数名  ： AD7190_WaitRdyGoLow
  * @ 功能说明： 数据等待
  * @ 参数    ： 无
  * @ 返回值  ： 无
  ********************************************************************/
void AD7190_WaitRdyGoLow(void)
{
	unsigned int timeOutCnt = 0xFFFFF;

	while (AD7190_RDY_STATE && timeOutCnt--)
	{

	}
}

/**********************************************************************
  * @ 函数名  ： AD7190_Calibrate
  * @ 功能说明： 校准指定通道
  * @ 参数    ： unsigned char mode：设定模式
								 unsigned short channel：通道
  * @ 返回值  ： 无
  ********************************************************************/
void AD7190_Calibrate(unsigned char mode, unsigned char channel)
{
	unsigned int oldRegValue = 0x0;
	unsigned int newRegValue = 0x0;

	AD7190_ChannelSelect(channel);
	oldRegValue = AD7190_GetRegisterValue(AD7190_REG_MODE, 3);
	oldRegValue &= ~AD7190_MODE_SEL(0x7);
	newRegValue = oldRegValue | AD7190_MODE_SEL(mode);
	//    AD7190_CS_ENABLE();
	AD7190_SetRegisterValue(AD7190_REG_MODE, newRegValue, 3);
	AD7190_WaitRdyGoLow();
	//    AD7190_CS_DISABLE();
}

/**********************************************************************
  * @ 函数名  ： AD7190_RangeSetup
  * @ 功能说明： 极性工作模式配置
  * @ 参数    ： unsigned char polarity：0：选择双极性
																				 1：选择单极性
								 unsigned char range：ADC输入范围
  * @ 返回值  ： 无
  ********************************************************************/
void AD7190_RangeSetup(unsigned char polarity, unsigned char range)
{
	unsigned int oldRegValue = 0x0;
	unsigned int newRegValue = 0x0;

	oldRegValue = AD7190_GetRegisterValue(AD7190_REG_CONF, 3);
	oldRegValue &= ~(AD7190_CONF_UNIPOLAR | AD7190_CONF_GAIN(0x7));
	newRegValue = oldRegValue | (polarity * AD7190_CONF_UNIPOLAR) | AD7190_CONF_GAIN(range) | AD7190_CONF_BUF;
	AD7190_SetRegisterValue(AD7190_REG_CONF, newRegValue, 3);
}

/**********************************************************************
  * @ 函数名  ： AD7190_MultiChannelSelect
  * @ 功能说明： 通道选择
  * @ 参数    ： unsigned short channel：通道
  * @ 返回值  ： 无
  ********************************************************************/
void AD7190_MultiChannelSelect(unsigned short channel)
{
	unsigned int oldRegValue = 0x0;
	unsigned int newRegValue = 0x0;

	oldRegValue = AD7190_GetRegisterValue(AD7190_REG_CONF, 3);
	oldRegValue &= ~(AD7190_CONF_CHAN(0xFF));
	newRegValue = oldRegValue | AD7190_CONF_CHAN(channel);
	AD7190_SetRegisterValue(AD7190_REG_CONF, newRegValue, 3);
}

/**********************************************************************
  * @ 函数名  ： AD7190_Continuous_ReadData
  * @ 功能说明： 连续读取数据
  * @ 参数    ： unsigned char cread：1：使能
																			0：失能
  * @ 返回值  ： 无
  ********************************************************************/
void AD7190_Continuous_ReadData(unsigned char cread)
{
	unsigned char registerWord = 0;

	if (cread == 1)
	{
		registerWord = 0x5C;
	}
	else
	{
		AD7190_WaitRdyGoLow();
		registerWord = 0x58;
	}

    /* 通过 BSP SPI 发送连续读/失能命令 */
    SPITransmit(ad7190_spi_ins, &registerWord, 1);
}

/**********************************************************************
  * @ 函数名  ： ad7190_unipolar_multichannel_conf
  * @ 功能说明： 多路单端输入AD采集配置
  * @ 参数    ： 无
  * @ 返回值  ： 无
  ********************************************************************/
void ad7190_unipolar_multichannel_conf(void)
{
    unsigned int command = 0x0;

	bias_data[0] = BIAS_VOLTAGE_IN1;
	bias_data[1] = BIAS_VOLTAGE_IN2;
	bias_data[2] = BIAS_VOLTAGE_IN3;
	bias_data[3] = BIAS_VOLTAGE_IN4;

	AD7190_CS_ENABLE();
	// chop enable
	AD7190_ChopSetting(1);

	/* Calibrates channel AIN1(+) - AINCOM(-). */
	AD7190_Calibrate(AD7190_MODE_CAL_INT_ZERO, AD7190_CH_AIN1P_AINCOM);
	/* Calibrates channel AIN2(+) - AINCOM(-). */
	AD7190_Calibrate(AD7190_MODE_CAL_INT_ZERO, AD7190_CH_AIN2P_AINCOM);
	/* Calibrates channel AIN3(+) - AINCOM(-). */
	AD7190_Calibrate(AD7190_MODE_CAL_INT_ZERO, AD7190_CH_AIN3P_AINCOM);
	/* Calibrates channel AIN4(+) - AINCOM(-). */
	AD7190_Calibrate(AD7190_MODE_CAL_INT_ZERO, AD7190_CH_AIN4P_AINCOM);

	/* Selects unipolar operation and ADC's input range to +-Vref/1. */
	AD7190_RangeSetup(1, AD7190_CONF_GAIN_1);
	/* Calibrates channel AIN1(+) - AINCOM(-). */
	AD7190_Calibrate(AD7190_MODE_CAL_INT_FULL, AD7190_CH_AIN1P_AINCOM);
	/* Calibrates channel AIN2(+) - AINCOM(-). */
	AD7190_Calibrate(AD7190_MODE_CAL_INT_FULL, AD7190_CH_AIN2P_AINCOM);
	/* Calibrates channel AIN3(+) - AINCOM(-). */
	AD7190_Calibrate(AD7190_MODE_CAL_INT_FULL, AD7190_CH_AIN3P_AINCOM);
	/* Calibrates channel AIN4(+) - AINCOM(-). */
	AD7190_Calibrate(AD7190_MODE_CAL_INT_FULL, AD7190_CH_AIN4P_AINCOM);

	// 使能：AD7190_CH_AIN1P_AINCOM
	//       AD7190_CH_AIN2P_AINCOM
	//       AD7190_CH_AIN3P_AINCOM
	//       AD7190_CH_AIN4P_AINCOM
	AD7190_MultiChannelSelect(0xF0);

	/* Performs a conversion. */
	command = AD7190_MODE_SEL(AD7190_MODE_CONT) | AD7190_MODE_DAT_STA | \
	          AD7190_MODE_CLKSRC(AD7190_CLK_EXT_MCLK1_2) | AD7190_MODE_RATE(12); //修改AD采集速度，设置为12，大约0.02s输出时间
	AD7190_SetRegisterValue(AD7190_REG_MODE, command, 3);

    AD7190_Continuous_ReadData(1);

    /* 切换为中断模式并启动首次接收，进入循环接收 → 回调解析 → 再次接收 */
    SPISetMode(ad7190_spi_ins, SPI_IT_MODE);
    SPIRecv(ad7190_spi_ins, SPI_buffer, 4);

}

/**********************************************************************
  * @ 函数名  ： AD7190_Reset
  * @ 功能说明： 模块复位
  * @ 参数    ： 无
  * @ 返回值  ： 无
  ********************************************************************/
void AD7190_Reset(void)
{
	unsigned char registerWord[7];

	registerWord[0] = 0x01;
	registerWord[1] = 0xFF;
	registerWord[2] = 0xFF;
	registerWord[3] = 0xFF;
	registerWord[4] = 0xFF;
	registerWord[5] = 0xFF;
	registerWord[6] = 0xFF;
    /* 通过 BSP SPI 发送复位命令 */
    SPITransmit(ad7190_spi_ins, registerWord, 7);
}

/**********************************************************************
  * @ 函数名  ： AD7190_INIT
  * @ 功能说明： AD7190初始化
  * @ 参数    ： 无
  * @ 返回值  ： 无
  ********************************************************************/
void AD7190_INIT(void)
{
	/*函数内临时变量，存储获取ID*/
	int regVal = 0;

    /* 注册 BSP SPI 实例（默认阻塞模式，便于初始化阶段寄存器读写） */
    if (ad7190_spi_ins == NULL)
    {
        SPI_Init_Config_s conf = {
            .spi_handle = &hspi_AD7190,
            .GPIOx = AD7190_CS_GPIO_Port,
            .cs_pin = AD7190_CS_Pin,
            .spi_work_mode = SPI_BLOCK_MODE,
            .callback = ad7190_spi_rx_callback,
            .id = NULL,
        };
        ad7190_spi_ins = SPIRegister(&conf);
    }

    /* 片选使能（BSP SPI 会在事务内自动控制片选，这里保持原语义不移除） */
    AD7190_CS_ENABLE();

	/*稍延时，等待模块准备完成*/
	HAL_Delay(5);

	while (1)
	{
		/*AD7190模块复位*/
        AD7190_Reset();
		
		HAL_Delay(5);

		/*检测是否获取到ID, regVal = 132*/
        regVal = AD7190_GetRegisterValue(AD7190_REG_ID, 1);

		/*获取ID失败*/
		if ((regVal & AD7190_ID_MASK) != ID_AD7190)
		{
			/*初始化标志置-1*/
			AD7190_init_flag = -1;

            /* 片选使能 */
            AD7190_CS_ENABLE();

			/*稍延时，等待模块准备完成*/
			HAL_Delay(5);
		}
		else
		{
			/*初始化标志置1*/
			AD7190_init_flag = 1;

			/*退出循环*/
			break;
		}
	}

    /*AD7190模块初始化*/
    ad7190_unipolar_multichannel_conf();
	
//	/*片选使能*/
//	AD7190_CS_ENABLE();
//	
//	HAL_SPI_Receive_IT(&hspi_AD7190, SPI_buffer, 4);
	
//	/*片选失能*/
//	AD7190_CS_DISABLE();
}

/**********************************************************************
  * @ 函数名  ： AD7190_data_analysis
  * @ 功能说明： AD7190数据解析
  * @ 参数    ： 无
  * @ 返回值  ： 无
  ********************************************************************/
/*模块超时标志*/
int time_out_flag = 0;

/*错误处理标志*/
int debug_flag = 0;

/*数据重复标志*/
int error_flag = 0;

/*spi通信接收数据存储数组*/
uint8_t SPI_buffer[4];
uint64_t number_counter[5];


/*上一次电压值数据存储数组*/
float voltage_data_last[4] = {0};

/* BSP SPI 实例回调：在一次接收完成后解析数据并发起下一次接收 */
static void ad7190_spi_rx_callback(SPIInstance *ins)
{
    (void)ins;
    AD7190_data_analysis();
    /* 循环接收下一帧数据 */
    SPIRecv(ad7190_spi_ins, SPI_buffer, 4);
}

/*spi通信接收数据存储数组*/
uint8_t sample[4];

/*临时变量，用于存储通道号*/
int8_t temp;

void AD7190_data_analysis(void)
{
	
	number_counter[4]++;

    /*模块就绪：由 BSP SPI 回调提供的 SPI_buffer 进行解析，不做阻塞接收*/
    if (AD7190_RDY_STATE == 0)
    {
        /* 接收帧有效性校验：丢弃 MSB=1 的帧 */
        if ((SPI_buffer[3] & 0x80) != 0)
        {
            time_out_flag++;
            return;
        }
		/*校验数据帧尾*/
		if ((sample[3] & 0x80) == 0)
		{
			/*获取通道号*/
            temp = (SPI_buffer[3] & 0x07) - 4;

			/*校验通道号是否正常*/
			if (temp >= 0)
			{
				/*获取数据解析*/
#if ZERO_MODE==1
        bias_data[temp]=((SPI_buffer[0]<<16)|(SPI_buffer[1]<<8)|SPI_buffer[2]);
#else        
        ad7190_data[temp]=((SPI_buffer[0]<<16) | (SPI_buffer[1]<<8) | SPI_buffer[2])-bias_data[temp];        
#endif
				/*通道号赋值*/
				number = temp;
				
				number_counter[number]++;
				
				/*电压值预处理*/
				voltage_data[number] = ad7190_data[number] >> 4;

				/*电压值处理*/
				voltage_data[number] = voltage_data[number] * REFERENCE_VOLTAGE / OPA_RES_R2 * OPA_RES_R1 / 0xFFFFF;

				/*采集数据极端异常处理*/
				if (voltage_data[number] < 0.0f || voltage_data[number] > 11000.0f)
				{
					/*超时标志置20进入超时处理*/
					time_out_flag = 10;
				}
				/*采集数据多次重复，模块死机处理*/
				else if (voltage_data[0] == voltage_data_last[0] && voltage_data[1] == voltage_data_last[1] && voltage_data[2] == voltage_data_last[2] && voltage_data[3] == voltage_data_last[3])
				{
					/*重复次数达到20次*/
					if (error_flag >= 10)
					{
						/*超时标志置20进入超时处理*/
						time_out_flag = 10;
					}
					/*重复次数未达到20次*/
					else
					{
						/*重复标志自增*/
						error_flag++;
					}
				}
				/*采集数据正常*/
				else
				{
					/*超时标志置0*/
					time_out_flag = 0;

					/*重复标志置0*/
					error_flag = 0;

					/*AD7190模块初始化成功标志置1*/
					AD7190_init_flag = 1;

					/*LED指示灯电平翻转*/
				}
//#endif
			}
		}
		/*数据校验未通过*/
		else
		{
			/*超时标志自增*/
			time_out_flag++;
		}
	}
	/*模块未就绪*/
	else
	{
		/*超时标志自增*/
		time_out_flag++;
	}

	/*上一次电压值赋值，用于下一周期计算*/
	memcpy(voltage_data_last, voltage_data, sizeof(voltage_data));
}

/******************************** 文件结束 ************************************/
