/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

 *******************************************************************************
  文 件 名: Saber_Inertia.c
  版 本 号: V20260408.1
  作    者: Xuan
  生成日期: 2026-04-08
  功能描述: Saber-IMU模块驱动
  补    充: 已增加 latest mailbox 与任务上下文 topic 发布

*******************************************************************************/
#include "IMU.h"
#include <stdio.h>
#include <stdint.h>
#include "string.h"
#include "FreeRTOS.h"
#include "task.h"
#include "bsp_usart.h" // 引入BSP-USART层头文件
#include "bsp_log.h"   // 引入日志功能
#include "bsp_dwt.h"
#include "led.h"
#include "stdlib.h"
#include "math.h"

#if defined(RSCF_C_PROJECT)
#include "bmi088_driver.h"
#include "bmi088_temp_control.h"
#endif

/*****************************私有函数声明*****************************/

/**
 * @brief 对一帧Saber协议数据进行解算
 * @param instance Saber模块实例
 * @param data 接收到的原始数据指针
 * @param sumlen 数据总长度
 */
static void Saber_DataDecode(SaberInstance* instance, uint8_t* data, uint32_t sumlen);

/**
 * @brief 串口接收回调函数,bsp_usart接收到数据后会调用此函数
 * @param data 接收到的数据指针
 * @param len 数据长度
 */
static void Saber_RxCallback(void* id, uint8_t* data, uint16_t len);

/**
 * @brief 将最新解算结果写入邮箱并通知发布任务
 * @param instance Saber模块实例
 */
static void SaberMailboxUpdateFromISR(SaberInstance* instance);

/**
 * @brief 将最新姿态帧写入邮箱
 * @param instance Saber模块实例
 * @param latest_frame 最新姿态帧
 */
static void SaberMailboxUpdateFrame(SaberInstance* instance, const SaberImuTopicData_t* latest_frame);

/**
 * @brief 从 latest mailbox 复制最新一帧
 * @param instance Saber模块实例
 * @param data_store 用于存储最新帧的指针
 * @param seq_store 可选，用于返回当前样本序号
 * @return uint8_t 1:邮箱有效, 0:邮箱无效
 */
static uint8_t SaberCopyLatestMailbox(SaberInstance* instance, SaberImuTopicData_t* data_store, uint32_t* seq_store);

#if defined(RSCF_C_PROJECT)
static uint8_t Bmi088UpdateFrame(void);
static float Bmi088NormalizeYawDeg(float yaw_deg);
static uint8_t Bmi088CopyLatestFrame(BMI088Frame_t* data_store);
static void Bmi088FrameToSaberTopic(const BMI088Frame_t* bmi_frame, SaberImuTopicData_t* latest_frame);
#endif


/**
 * @brief BCC异或校验码计算
 * @param addr 数据起始地址
 * @param len 数据长度
 * @return uint8_t 计算出的校验码
 */
static uint8_t Atom_BCC(uint8_t* addr, uint16_t len);

/**************************************************************
    @brief:		BCC校验码的计算
    @param:
    @retval:
    @supplement:
**************************************************************/
static uint8_t Atom_BCC(uint8_t* addr, uint16_t len)
{
    unsigned char* DataPoint;
    DataPoint = addr;
    unsigned char XorData = 0;
    unsigned short DataLength = len;

    while (DataLength--)
    {
        XorData = XorData ^ *DataPoint;
        DataPoint++;
    }
    return XorData;
}

/**
 * @brief 内部函数,用于初始化模式设置的Saber_Config_t结构体
 * @param ptr 指向要初始化的Saber_Config_t结构体
 * @param CID Class ID
 * @param MID Message ID
 */
static void Saber_ModeInit(Saber_Config_t* ptr, uint8_t CID, uint8_t MID)
{
    ptr->Preamble[0] = 0x41;
    ptr->Preamble[1] = 0x78;
    ptr->MADDR = 0xFF;
    ptr->CID = CID;
    ptr->MID = MID;
    ptr->PL = 0x00;
    ptr->TALL = 0x6D;
}

/**
 * @brief 设置Saber模块工作模式
 * @param instance Saber模块实例
 * @param CID Class ID
 * @param MID Message ID
 */
void SaberSetMode(SaberInstance* instance, uint8_t CID, uint8_t MID)
{
#if defined(RSCF_C_PROJECT)
    UNUSED(instance);
    UNUSED(CID);
    UNUSED(MID);
    return;
#else
    static uint8_t txbuf[8]; // 使用static, 避免栈内存释放导致DMA发送错误
    Saber_Config_t config_cmd;
    int i = 0;
    Saber_ModeInit(&config_cmd, CID, MID);
    txbuf[i++] = config_cmd.Preamble[0];
    txbuf[i++] = config_cmd.Preamble[1];
    txbuf[i++] = config_cmd.MADDR;
    txbuf[i++] = config_cmd.CID;
    txbuf[i++] = config_cmd.MID;
    txbuf[i++] = config_cmd.PL;
    config_cmd.Atom_BCC = Atom_BCC(txbuf, 6);
    txbuf[i++] = config_cmd.Atom_BCC;
    txbuf[i++] = config_cmd.TALL;

    // 使用bsp_usart提供的发送函数
    USARTSend(instance->usart_instance, txbuf, 8, USART_TRANSFER_DMA);
#endif
}

/**
 * @brief 串口接收回调函数,bsp_usart接收到数据后会调用此函数
 * @param id 模块实例指针
 * @param data 接收到的数据指针
 * @param len 数据长度
 */
static void Saber_RxCallback(void* id, uint8_t* data, uint16_t len)
{
    SaberInstance* instance = (SaberInstance*)id;

    if ((instance == NULL) || (data == NULL) || (len < 3U))
    {
        return;
    }

    /* 只有在接收到的包头为Axm时才才进行打印 */
    if ((data[0] == 'A') && (data[1] == 'x') && (data[len - 1] == 'm'))
    {
        /* 复制数据用于调试 */
        memcpy(instance->rx_buff, data, len > 60 ? 60 : len);
        /* 解码数据 */
        Saber_DataDecode(instance, data, len);
        /* 解析完成后仅更新 latest mailbox 并通知任务发布 */
        SaberMailboxUpdateFromISR(instance);
        /* 上报 IMU 数据心跳与活跃状态 */
        LedStatusBeat(LED_STATUS_IMU);
        LedStatusMarkActivity(LED_STATUS_IMU, 200U);
    }
}

/**
 * @brief 惯导模块初始化
 * @note  此函数会初始化Saber惯导模块,并注册bsp_usart服务以接收数据
 */
SaberInstance* SaberRegister(Saber_Init_Config_s* config)
{
    SaberInstance* instance = (SaberInstance*)malloc(sizeof(SaberInstance));
    memset(instance, 0, sizeof(SaberInstance));

    USART_Init_Config_s conf;
    conf.usart_handle = config->usart_handle;
    conf.module_callback = Saber_RxCallback;
    conf.recv_buff_size = 57; // 根据协议和实际情况设置
    conf.moduleinstance = instance; // 将模块实例指针传递给bsp_usart

    instance->usart_instance = USARTRegister(&conf);

    return instance;
}

/**
 * @brief 获取Saber模块的欧拉角数据
 * @param instance Saber模块实例
 * @return CapeEuler_Data_t 包含roll, pitch, yaw的结构体
 */
CapeEuler_Data_t SaberGetEuler(SaberInstance* instance)
{
#if defined(RSCF_C_PROJECT)
    BMI088Frame_t latest_frame = {0};
    CapeEuler_Data_t euler_data = {0};

    UNUSED(instance);
    if (Bmi088CopyLatestFrame(&latest_frame) != 0U)
    {
        euler_data = latest_frame.euler_data;
    }
    return euler_data;
#else
    return instance->euler_data;
#endif
}

/**
 * @brief 从Saber模块获取数据,会清除更新标志位
 * @param instance Saber模块实例
 * @param data_store 用于存储数据的指针
 * @return uint8_t 1:获取到新数据, 0:没有新数据
 */
uint8_t SaberAcquire(SaberInstance* instance, CapeEuler_Data_t* data_store)
{
#if defined(RSCF_C_PROJECT)
    static uint32_t s_last_acquired_seq = 0U;
    BMI088Frame_t latest_frame = {0};

    UNUSED(instance);
    if (data_store == NULL)
    {
        return 0U;
    }

    if (Bmi088CopyLatestFrame(&latest_frame) == 0U)
    {
        return 0U;
    }

    if (latest_frame.sample_seq == s_last_acquired_seq)
    {
        return 0U;
    }

    *data_store = latest_frame.euler_data;
    s_last_acquired_seq = latest_frame.sample_seq;
    return 1U;
#else
    SaberImuTopicData_t latest_frame = {0};
    uint32_t latest_seq = 0U;

    if ((instance == NULL) || (data_store == NULL))
    {
        return 0;
    }

    if (SaberCopyLatestMailbox(instance, &latest_frame, &latest_seq) == 0U)
    {
        return 0;
    }

    if (latest_seq == instance->last_acquired_seq)
    {
        return 0;
    }

    memcpy(data_store, &latest_frame.euler_data, sizeof(CapeEuler_Data_t));
    instance->last_acquired_seq = latest_seq;
    instance->data_updated_flag = 0U;
    return 1;
#endif
}

static void Saber_DataDecode(SaberInstance* instance, uint8_t* data, uint32_t sumlen)
{
    uint32_t count = 6U;

    // 循环直到剩余数据等于6字节（帧尾：BCC+TALL=2字节）
    // 添加安全检查避免越界
    while ((sumlen > (count + 6U)) && ((count + 16U) < sumlen))
    {
        // 读取PID (小端模式：低字节在前)
        // 先读取高低字节再单独自增count
        uint16_t PID = (uint16_t)data[count] | ((uint16_t)data[count + 1] << 8);
        count++; // 读取后将索引移到高字节位置

        // 根据PID判断数据长度和处理方式
        switch (PID)
        {
        case (CalAcc_Enable_ID):
            {
                count = count + 2; // 跳过Reserve1+Reserve2
                memcpy(&instance->cal_acc_data.CalXaxis_Data, (const void*)&data[count], 12);
            }
            break;

        case (KalmanAcc_Enable_ID):
            {
                count = count + 2; // 跳过Reserve1+Reserve2
                memcpy(&instance->kalman_acc_data.Xaxis_Data, (const void*)&data[count], 12);
            }
            break;

        case (CalGyro_Enable_ID):
            {
                count = count + 2; // 跳过Reserve1+Reserve2
                memcpy(&instance->cal_gyro_data.CalXaxis_Data, (const void*)&data[count], 12);
            }
            break;

        case (KalmanGyro_Enable_ID):
            {
                count = count + 2;
                memcpy(&instance->kalman_gyro_data.Xaxis_Data, (const void*)&data[count], 12);
            }
            break;

        case (CapeEuler_Enable_ID):
            {
                count = count + 2;
                memcpy(&instance->euler_data.roll, (const void*)&data[count], 12);
            }
            break;

        default:
            break;
        }

        count = count + 12; // 移动到下一个数据包位置
    }
}

SaberInstance* g_saber_instance = NULL;
TaskHandle_t g_saber_imu_topic_task_handle = NULL;

#if defined(RSCF_C_PROJECT)
static BMI088Frame_t s_bmi088_frame = {0};
static Publisher_t* s_imu_topic_publisher = NULL;
static uint32_t s_last_published_seq = 0U;
#endif

/**********************************************************************
  * @brief   从 ISR 路径刷新 latest mailbox 并通知发布任务
  * @param   instance: Saber 模块实例
  * @retval  无
  ********************************************************************/
static void SaberMailboxUpdateFromISR(SaberInstance* instance)
{
    SaberImuTopicData_t latest_frame = {0};
    UBaseType_t irq_state;

    if (instance == NULL)
    {
        return;
    }

    latest_frame.kalman_acc_data = instance->kalman_acc_data;
    latest_frame.kalman_gyro_data = instance->kalman_gyro_data;
    latest_frame.euler_data = instance->euler_data;
    latest_frame.update_tick = (uint32_t)DWT_GetTimeline_ms();
    irq_state = taskENTER_CRITICAL_FROM_ISR();
    latest_frame.sample_seq = instance->latest_mailbox.latest_seq + 1U;
    instance->latest_mailbox.frame = latest_frame;
    instance->latest_mailbox.latest_seq = latest_frame.sample_seq;
    instance->latest_mailbox.valid = 1U;
    instance->data_updated_flag = 1U;
    taskEXIT_CRITICAL_FROM_ISR(irq_state);

    if (g_saber_imu_topic_task_handle != NULL)
    {
        BaseType_t high_priority_task_woken = pdFALSE;
        vTaskNotifyGiveFromISR(g_saber_imu_topic_task_handle, &high_priority_task_woken);
        portYIELD_FROM_ISR(high_priority_task_woken);
    }
}

/**********************************************************************
  * @brief   将最新姿态帧写入 latest mailbox
  * @param   instance: Saber 模块实例
  * @param   latest_frame: 最新姿态帧
  * @retval  无
  ********************************************************************/
static void SaberMailboxUpdateFrame(SaberInstance* instance, const SaberImuTopicData_t* latest_frame)
{
    if ((instance == NULL) || (latest_frame == NULL))
    {
        return;
    }

    taskENTER_CRITICAL();
    instance->latest_mailbox.frame = *latest_frame;
    instance->latest_mailbox.latest_seq = latest_frame->sample_seq;
    instance->latest_mailbox.valid = 1U;
    instance->data_updated_flag = 1U;
    taskEXIT_CRITICAL();
}

/**********************************************************************
  * @brief   从 latest mailbox 拷贝最近一帧完整姿态数据
  * @param   instance: Saber 模块实例
  * @param   data_store: 输出数据指针
  * @param   seq_store: 输出序号指针，可为空
  * @retval  1-成功，0-无有效数据
  ********************************************************************/
static uint8_t SaberCopyLatestMailbox(SaberInstance* instance, SaberImuTopicData_t* data_store, uint32_t* seq_store)
{
    uint8_t valid = 0U;

    if ((instance == NULL) || (data_store == NULL))
    {
        return 0U;
    }

    taskENTER_CRITICAL();
    valid = instance->latest_mailbox.valid;
    if (valid != 0U)
    {
        *data_store = instance->latest_mailbox.frame;
        if (seq_store != NULL)
        {
            *seq_store = instance->latest_mailbox.latest_seq;
        }
    }
    taskEXIT_CRITICAL();

    return valid;
}

#if defined(RSCF_C_PROJECT)
/**********************************************************************
  * @brief   将偏航角约束到 (-180, 180] 区间
  * @param   yaw_deg: 原始偏航角
  * @retval  归一化后的偏航角
  ********************************************************************/
static float Bmi088NormalizeYawDeg(float yaw_deg)
{
    while (yaw_deg > 180.0f)
    {
        yaw_deg -= 360.0f;
    }

    while (yaw_deg <= -180.0f)
    {
        yaw_deg += 360.0f;
    }

    return yaw_deg;
}

/**********************************************************************
  * @brief   复制最新 BMI088 数据帧
  * @param   data_store: 输出数据指针
  * @retval  1-成功，0-无有效数据
  ********************************************************************/
static uint8_t Bmi088CopyLatestFrame(BMI088Frame_t* data_store)
{
    uint8_t valid = 0U;

    if (data_store == NULL)
    {
        return 0U;
    }

    taskENTER_CRITICAL();
    valid = s_bmi088_frame.valid;
    if (valid != 0U)
    {
        *data_store = s_bmi088_frame;
    }
    taskEXIT_CRITICAL();

    return valid;
}

/**********************************************************************
  * @brief   将 BMI088 数据帧转换为兼容 Saber 的姿态帧
  * @param   bmi_frame: BMI088 数据帧
  * @param   latest_frame: Saber 兼容帧输出指针
  * @retval  无
  ********************************************************************/
static void Bmi088FrameToSaberTopic(const BMI088Frame_t* bmi_frame, SaberImuTopicData_t* latest_frame)
{
    if ((bmi_frame == NULL) || (latest_frame == NULL))
    {
        return;
    }

    memset(latest_frame, 0, sizeof(*latest_frame));
    latest_frame->kalman_acc_data.Xaxis_Data = bmi_frame->bmi088_data.Accel[0];
    latest_frame->kalman_acc_data.Yaxis_Data = bmi_frame->bmi088_data.Accel[1];
    latest_frame->kalman_acc_data.Zaxis_Data = bmi_frame->bmi088_data.Accel[2];
    latest_frame->kalman_gyro_data.Xaxis_Data = bmi_frame->bmi088_data.Gyro[0] * 57.2957795f;
    latest_frame->kalman_gyro_data.Yaxis_Data = bmi_frame->bmi088_data.Gyro[1] * 57.2957795f;
    latest_frame->kalman_gyro_data.Zaxis_Data = bmi_frame->bmi088_data.Gyro[2] * 57.2957795f;
    latest_frame->euler_data = bmi_frame->euler_data;
    latest_frame->update_tick = bmi_frame->update_tick;
    latest_frame->sample_seq = bmi_frame->sample_seq;
}

/**********************************************************************
  * @brief   读取板载 BMI088，并写入 BMI088 最新姿态帧
  * @retval  1-成功，0-失败
  ********************************************************************/
static uint8_t Bmi088UpdateFrame(void)
{
    static uint32_t s_last_tick_ms = 0U;
    static uint32_t s_last_log_tick_ms = 0U;
    static float s_yaw_deg = 0.0f;
    BMI088Frame_t latest_frame = {0};
    uint32_t now_tick_ms = 0U;
    float dt_s = 0.0f;
    float acc_yz_norm = 0.0f;

    if (BMI088_Read(&BMI088) == false)
    {
        return 0U;
    }

    BMI088TempControlUpdate(BMI088.Temperature);

    now_tick_ms = (uint32_t)DWT_GetTimeline_ms();
    if (s_last_tick_ms == 0U)
    {
        s_last_tick_ms = now_tick_ms;
    }

    dt_s = ((float)((uint32_t)(now_tick_ms - s_last_tick_ms))) * 0.001f;
    if ((dt_s <= 0.0f) || (dt_s > 0.1f))
    {
        dt_s = 0.005f;
    }
    s_last_tick_ms = now_tick_ms;

    acc_yz_norm = sqrtf((BMI088.Accel[1] * BMI088.Accel[1]) + (BMI088.Accel[2] * BMI088.Accel[2]));
    latest_frame.bmi088_data = BMI088;
    latest_frame.euler_data.roll = atan2f(BMI088.Accel[1], BMI088.Accel[2]) * 57.2957795f;
    latest_frame.euler_data.pitch = atan2f(-BMI088.Accel[0], acc_yz_norm) * 57.2957795f;

    s_yaw_deg = Bmi088NormalizeYawDeg(s_yaw_deg + BMI088.Gyro[2] * 57.2957795f * dt_s);
    latest_frame.euler_data.yaw = s_yaw_deg;
    latest_frame.update_tick = now_tick_ms;
    latest_frame.valid = 1U;

    taskENTER_CRITICAL();
    latest_frame.sample_seq = s_bmi088_frame.sample_seq + 1U;
    s_bmi088_frame = latest_frame;
    taskEXIT_CRITICAL();

    LedStatusBeat(LED_STATUS_IMU);
    LedStatusMarkActivity(LED_STATUS_IMU, 200U);

    if ((uint32_t)(now_tick_ms - s_last_log_tick_ms) >= 500U)
    {
        s_last_log_tick_ms = now_tick_ms;
        LOGINFO("[imu] ax=%ld ay=%ld az=%ld gx=%ld gy=%ld gz=%ld t=%ld pwm=%u",
                (long)(BMI088.Accel[0] * 1000.0f),
                (long)(BMI088.Accel[1] * 1000.0f),
                (long)(BMI088.Accel[2] * 1000.0f),
                (long)(BMI088.Gyro[0] * 5729.57795f),
                (long)(BMI088.Gyro[1] * 5729.57795f),
                (long)(BMI088.Gyro[2] * 5729.57795f),
                (long)(BMI088.Temperature * 100.0f),
                (unsigned)BMI088TempControlGetLastPwmRaw());
    }

    return 1U;
}
#endif

/**********************************************************************
  * @brief   初始化 Saber IMU topic 发布资源
  * @param   无
  * @retval  无
  ********************************************************************/
void SaberTopicInit(void)
{
#if defined(RSCF_C_PROJECT)
    if (s_imu_topic_publisher == NULL)
    {
        s_imu_topic_publisher = PubRegister(SABER_IMU_TOPIC_NAME, sizeof(SaberImuTopicData_t));
    }
    return;
#else
    if ((g_saber_instance == NULL) || (g_saber_instance->topic_publisher != NULL))
    {
        return;
    }

    g_saber_instance->topic_publisher = PubRegister(SABER_IMU_TOPIC_NAME, sizeof(SaberImuTopicData_t));
#endif
}

/**********************************************************************
  * @brief   读取 latest mailbox 中的最新姿态数据
  * @param   data_store: 输出数据指针
  * @retval  1-成功，0-无有效数据
  ********************************************************************/
uint8_t SaberTryGetLatestTopicData(SaberImuTopicData_t* data_store)
{
#if defined(RSCF_C_PROJECT)
    BMI088Frame_t latest_frame = {0};

    if ((data_store == NULL) || (Bmi088CopyLatestFrame(&latest_frame) == 0U))
    {
        return 0U;
    }

    Bmi088FrameToSaberTopic(&latest_frame, data_store);
    return 1U;
#else
    if ((g_saber_instance == NULL) || (data_store == NULL))
    {
        return 0U;
    }

    return SaberCopyLatestMailbox(g_saber_instance, data_store, NULL);
#endif
}

#if defined(RSCF_C_PROJECT)
uint8_t BMI088TryGetLatestFrame(BMI088Frame_t* out)
{
    return Bmi088CopyLatestFrame(out);
}
#endif

/**********************************************************************
  * @brief   绑定 Saber IMU topic 发布任务句柄
  * @param   task_handle: 任务句柄
  * @retval  无
  ********************************************************************/
void SaberSetTopicTaskHandle(TaskHandle_t task_handle)
{
    g_saber_imu_topic_task_handle = task_handle;
}

/**********************************************************************
  * @brief   Saber IMU topic 发布任务主体
  * @param   argument: 任务参数
  * @retval  无
  * @note    仅在任务上下文中把最新姿态数据发布到 message_center
  ********************************************************************/
void SaberPublishTask(void* argument)
{
    SaberImuTopicData_t latest_frame = {0};
    uint32_t latest_seq = 0U;

    (void)argument;

#if defined(RSCF_C_PROJECT)
    for (;;)
    {
        BMI088Frame_t bmi_frame = {0};

        if ((Bmi088UpdateFrame() != 0U) &&
            (s_imu_topic_publisher != NULL) &&
            (Bmi088CopyLatestFrame(&bmi_frame) != 0U) &&
            (bmi_frame.sample_seq != s_last_published_seq))
        {
            Bmi088FrameToSaberTopic(&bmi_frame, &latest_frame);
            latest_seq = bmi_frame.sample_seq;
            PubPushMessage(s_imu_topic_publisher, &latest_frame);
            s_last_published_seq = latest_seq;
        }
        else
        {
            LedStatusSetHealthy(LED_STATUS_IMU, 0U);
        }

        vTaskDelay(pdMS_TO_TICKS(5));
    }
#else
    if (g_saber_imu_topic_task_handle == NULL)
    {
        g_saber_imu_topic_task_handle = xTaskGetCurrentTaskHandle();
    }

    for (;;)
    {
        if ((g_saber_instance != NULL) && (g_saber_instance->topic_publisher != NULL) &&
            (SaberCopyLatestMailbox(g_saber_instance, &latest_frame, &latest_seq) != 0U) &&
            (latest_seq != g_saber_instance->last_published_seq))
        {
            PubPushMessage(g_saber_instance->topic_publisher, &latest_frame);
            g_saber_instance->last_published_seq = latest_seq;
            continue;
        }

        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    }
#endif
}

/**********************************************************************
  * @brief   初始化 Saber IMU 模块与 topic 发布资源
  * @param   无
  * @retval  无
  ********************************************************************/
void SaberInit(void)
{
#if defined(RSCF_C_PROJECT)
    memset(&s_bmi088_frame, 0, sizeof(s_bmi088_frame));
    s_last_published_seq = 0U;
    g_saber_instance = NULL;
    SaberTopicInit();
    if (BMI088Init(NULL, 0U) == BMI088_NO_ERROR)
    {
        BMI088TempControlInit();
        LedStatusSetHealthy(LED_STATUS_IMU, 1U);
        LOGINFO("[imu] RSCF_C BMI088 初始化完成");
    }
    else
    {
        LedStatusSetHealthy(LED_STATUS_IMU, 0U);
        LOGERROR("[imu] RSCF_C BMI088 初始化失败 err=0x%02X", BMI088_GetLastError());
    }
#else
    Saber_Init_Config_s SaberInit_Config;
    SaberInit_Config.usart_handle = &huart6;
    g_saber_instance = SaberRegister(&SaberInit_Config);
    SaberTopicInit();

    if (g_saber_instance != NULL)
    {
        /* 初始化成功后先标记 IMU 通道健康 */
        LedStatusSetHealthy(LED_STATUS_IMU, 1U);
    }
    else
    {
        /* 初始化失败时直接熄灭 IMU 状态灯 */
        LedStatusSetHealthy(LED_STATUS_IMU, 0U);
    }
#endif
}

