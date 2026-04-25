# Function Comment Format Guide

## Language Requirement

**All function comments MUST be written in Chinese (UTF-8 encoding).**

## Standard Doxygen Format

All functions must use the standard Doxygen comment format:

```c
/**
 * @brief   函数功能简要描述
 * @param   param_name: 参数描述
 * @retval  返回值描述
 * @note    额外说明（可选）
 * @todo    待完成工作（可选）
 */
```

## Required Tags

### @brief
- 单行描述函数用途
- 以动词开头（初始化、处理、获取、设置等）
- 简洁但描述清晰

**Examples:**
```c
@brief   使用给定配置初始化UART外设
@brief   处理接收到的CAN消息并更新电机状态
@brief   根据当前误差计算PID输出
```

**中文示例:**
```c
@brief   初始化模板模块
@brief   处理接收到的数据
@brief   计算电机控制输出
```

### @param
- 每个参数一行
- 格式：`@param name: 描述`
- 指针参数可标注方向：`[in]`、`[out]`、`[in,out]`

**Examples:**
```c
@param   huart: UART句柄指针
@param   buffer: [out] 存储接收数据的缓冲区
@param   length: [in] 要接收的字节数
```

**中文示例:**
```c
@param   config: 配置结构体指针
@param   data: [out] 接收数据缓冲区
@param   len: [in] 数据长度（字节）
```

### @retval
- 描述所有可能的返回值
- 无返回值函数使用：`@retval  无`
- 状态码需列出每个可能的值

**Examples:**
```c
@retval  HAL_OK 操作成功
@retval  HAL_ERROR 参数检查失败
@retval  HAL_BUSY UART正在使用中
@retval  HAL_TIMEOUT 操作超时
```

**中文示例:**
```c
@retval  TEMPLATE_STATUS_OK 成功
@retval  TEMPLATE_STATUS_ERROR 参数错误
@retval  TEMPLATE_STATUS_BUSY 设备忙
@retval  TEMPLATE_STATUS_TIMEOUT 操作超时
```

## Optional Tags

### @note
- 额外实现细节
- 使用约束或要求
- 副作用说明

**Examples:**
```c
@note    必须在调用其他UART操作前调用此函数
@note    此操作期间将禁用中断
@note    缓冲区长度必须至少为8字节
```

**中文示例:**
```c
@note    必须在调用其他函数前初始化
@note    中断在此期间会被禁用
@note    缓冲区长度至少为8字节
```

### @warning
- 关于函数行为的重要警告
- 潜在陷阱

**Examples:**
```c
@warning 此函数会阻塞直到传输完成
@warning 不要在中断上下文中调用
```

**中文示例:**
```c
@warning 此函数会阻塞直到传输完成
@warning 不要在中断上下文中调用
```

### @see
- 相关函数或文档

**Examples:**
```c
@see     UART_Init
@see     HAL_UART_Transmit_DMA
```

**中文示例:**
```c
@see     Template_Init
@see     HAL_UART_Receive_IT
```

### @todo
- 待完成工作、改进项或待处理任务
- 用于跟踪计划中的增强功能
- 可以有多个 @todo 标签

**Examples:**
```c
@todo    添加边界情况错误处理
@todo    优化算法以满足实时性能要求
@todo    实现此函数的单元测试
@todo    添加多实例支持
```

**中文示例:**
```c
@todo    添加无效数据长度错误处理
@todo    优化大数据集处理性能
@todo    实现异步处理模式
@todo    添加多实例支持
```

**Complete Example with @todo:**
```c
/**
 * @brief   串口接收回调函数
 * @param   id: 模块实例指针
 * @param   data: 接收数据指针
 * @param   len: 数据长度
 * @todo    添加无效数据长度错误处理
 * @todo    实现超时机制
 */
static void UART_RxCallback(void* id, uint8_t* data, uint16_t len);
```

## Complete Examples (Chinese)

### Simple Function (No Parameters)
```c
/**
 * @brief   获取系统节拍计数（毫秒）
 * @param   无
 * @retval  当前节拍计数
 * @note    49.7天后会溢出回绕
 */
uint32_t GetTick(void);
```

### Function with Parameters and Return Value
```c
/**
 * @brief   使用轮询模式通过UART发送数据
 * @param   huart: UART句柄指针
 * @param   data: 要发送的数据缓冲区
 * @param   len: 要发送的字节数
 * @retval  HAL_OK 成功，HAL_ERROR 失败
 * @note    此函数会阻塞直到传输完成
 * @warning 最大阻塞时间取决于波特率和数据长度
 */
HAL_Status_t UART_Transmit(UART_HandleTypeDef *huart, uint8_t *data, uint16_t len);
```

### Callback Function
```c
/**
 * @brief   串口接收完成回调函数
 * @param   huart: HAL UART句柄指针
 * @retval  无
 * @note    UART接收完成时自动调用
 * @see     HAL_UART_Receive_IT
 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart);
```

### Complex Function with Multiple Parameters
```c
/**
 * @brief   使用PID参数初始化电机控制器
 * @param   motor_id: 电机标识符（0-3）
 * @param   pid_params: [in] PID配置结构体指针
 * @param   callback: [in] 错误处理回调函数（可选）
 * @retval  MOTOR_OK 成功
 * @retval  MOTOR_ERR_INVALID_ID 电机ID超出范围
 * @retval  MOTOR_ERR_NULL_PTR pid_params为空
 * @note    pid_params在电机反初始化前必须保持有效
 * @warning 运行期间更改PID参数可能导致不稳定
 * @todo    添加PID参数范围检查
 * @todo    实现自动调谐功能
 */
Motor_Status_t Motor_Init(uint8_t motor_id, PID_Params_t *pid_params, 
                          Motor_ErrorCallback_t callback);
```

## Formatting Rules

1. **Comment Block**: Use `/** */` (not `/* */`)
2. **Indentation**: 1 space after `*` for each line
3. **Alignment**: Align descriptions after tag names
4. **Line Length**: Keep lines under 80 characters when possible
5. **Language**: **Use Chinese for all documentation (UTF-8 encoding)**

## Migration from Old Format

Old format:
```c
/**********************************************************************
  * @ 函数名  ： HAL_UART_RxCpltCallback
  * @ 功能说明： 串口接收中断回调函数
  * @ 参数    ： UART_HandleTypeDef *huart：HAL库串口参数结构体
  * @ 返回值  ： 无
  * @ 涉及变量： 无
  ********************************************************************/
```

New format:
```c
/**
 * @brief   串口接收完成回调函数
 * @param   huart: HAL UART句柄指针
 * @retval  无
 * @note    UART接收完成时自动调用
 */
```

## Inline Comment Rules

**❌ FORBIDDEN - End-of-line comments:**
```c
data[i] = data[i];  /* 占位操作 */
```

**✅ REQUIRED - Comments above code:**
```c
/* 占位操作 */
data[i] = data[i];
```

**Rules:**
- Use `/* */` format for all inline comments
- Comments MUST be placed on the line BEFORE the code
- NEVER place comments at the end of a code line
- All comments MUST be in Chinese (UTF-8)
