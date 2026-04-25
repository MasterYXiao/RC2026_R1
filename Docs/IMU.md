### Saber-IMU 模块使用说明

**功能:** 驱动Saber-IMU惯性测量单元，获取姿态数据（如欧拉角）。

#### 快速上手

1. **包含头文件**
   ```c
   #include "IMU.h"
   ```

2. **初始化**
   在程序初始化部分，调用 `SaberRegister` 来注册IMU实例。你需要提供一个 `UART_HandleTypeDef` 的句柄。

   ```c
   // 定义一个全局的IMU实例指针
   SaberInstance *my_imu;
   
   void xxx_init(void)
   {
       Saber_Init_Config_s imu_config;
       imu_config.usart_handle = &huart3; // 替换为你的UART句柄, e.g., &huart3
   
       my_imu = SaberRegister(&imu_config);
   }
       // (可选) 设置IMU输出欧拉角数据
       // 如果不设置，可能需要根据IMU默认配置来解析数据
       SaberSetMode(my_imu, 0x04, CapeEuler_Enable_ID);
   }需要使用IMU数据的循环或任务中，调用 `SaberAcquire`。
   ```
   ```c
3. **读取数据**ot_task(void)
   在需要使用IMU数据的循环或任务中，调用 `SaberAcquire`。
   CapeEuler_Data_t euler_angles;
   ```c
   void robot_task(void)
   {   if (SaberAcquire(my_imu, &euler_angles))
       CapeEuler_Data_t euler_angles;
           // 获取成功，使用数据
       // 检查是否有新的数据ll = euler_angles.roll;
       if (SaberAcquire(my_imu, &euler_angles))
       {   float yaw = euler_angles.yaw;
           // 获取成功，使用数据
           float roll = euler_angles.roll;
           float pitch = euler_angles.pitch;
           float yaw = euler_angles.yaw;
       // ... 在这里使用姿态数据 ...
        }
   }
   ```