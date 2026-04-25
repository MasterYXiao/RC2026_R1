/**
 * @file packet_handlers.hpp
 * @brief 数据包处理器接口头文件（自动生成）
 * 
 * 该文件由代码生成器自动生成，请勿手动修改。
 * 协议版本: 2.0.0
 */

#ifndef MCU_COMM_PACKET_HANDLERS_HPP
#define MCU_COMM_PACKET_HANDLERS_HPP

#include <cstdint>
#include <vector>

namespace mcu_comm {

#define SYSTEM_STATUS_NUM_BYTES 5U
#define SYSTEM_STATUS_INIT_DONE_OFFSET 0U
#define SYSTEM_STATUS_INIT_DONE_WIDTH  1U
#define SYSTEM_STATUS_ODOM_OK_OFFSET 1U
#define SYSTEM_STATUS_ODOM_OK_WIDTH  1U
#define SYSTEM_STATUS_TASK_ALL_OK_OFFSET 2U
#define SYSTEM_STATUS_TASK_ALL_OK_WIDTH  1U
#define SYSTEM_STATUS_PEER_MCU_COMM_OK_OFFSET 3U
#define SYSTEM_STATUS_PEER_MCU_COMM_OK_WIDTH  1U
#define SYSTEM_STATUS_IMU_STATE_OFFSET 4U
#define SYSTEM_STATUS_IMU_STATE_WIDTH  2U
#define SYSTEM_STATUS_CTRL_MODE_OFFSET 6U
#define SYSTEM_STATUS_CTRL_MODE_WIDTH  2U
#define SYSTEM_STATUS_HEADING_MODE_OFFSET 8U
#define SYSTEM_STATUS_HEADING_MODE_WIDTH  2U
#define SYSTEM_STATUS_VELOCITY_FRAME_OFFSET 10U
#define SYSTEM_STATUS_VELOCITY_FRAME_WIDTH  1U
#define SYSTEM_STATUS_SERVICE_ID_OFFSET 16U
#define SYSTEM_STATUS_SERVICE_ID_WIDTH  2U
#define SYSTEM_STATUS_SERVICE_RESULT_OFFSET 18U
#define SYSTEM_STATUS_SERVICE_RESULT_WIDTH  2U
#define SYSTEM_STATUS_SERVICE_TICKET_OFFSET 20U
#define SYSTEM_STATUS_SERVICE_TICKET_WIDTH  2U
#define SYSTEM_STATUS_ACTION_ID_OFFSET 24U
#define SYSTEM_STATUS_ACTION_ID_WIDTH  2U
#define SYSTEM_STATUS_ACTION_STATE_OFFSET 26U
#define SYSTEM_STATUS_ACTION_STATE_WIDTH  3U
#define SYSTEM_STATUS_ACTION_TICKET_OFFSET 29U
#define SYSTEM_STATUS_ACTION_TICKET_WIDTH  2U
#define SYSTEM_STATUS_ACTION_RESULT_OFFSET 32U
#define SYSTEM_STATUS_ACTION_RESULT_WIDTH  2U
#define SYSTEM_STATUS_ACTION_PROGRESS_OFFSET 34U
#define SYSTEM_STATUS_ACTION_PROGRESS_WIDTH  6U
#define SYSTEM_CMD_NUM_BYTES 3U
#define SYSTEM_CMD_SERVICE_ID_OFFSET 0U
#define SYSTEM_CMD_SERVICE_ID_WIDTH  2U
#define SYSTEM_CMD_SERVICE_ARG_OFFSET 2U
#define SYSTEM_CMD_SERVICE_ARG_WIDTH  2U
#define SYSTEM_CMD_SERVICE_TICKET_OFFSET 4U
#define SYSTEM_CMD_SERVICE_TICKET_WIDTH  2U
#define SYSTEM_CMD_ACTION_ID_OFFSET 8U
#define SYSTEM_CMD_ACTION_ID_WIDTH  2U
#define SYSTEM_CMD_ACTION_CMD_OFFSET 10U
#define SYSTEM_CMD_ACTION_CMD_WIDTH  2U
#define SYSTEM_CMD_ACTION_TICKET_OFFSET 12U
#define SYSTEM_CMD_ACTION_TICKET_WIDTH  2U
#define SYSTEM_CMD_ACTION_PARAM_OFFSET 16U
#define SYSTEM_CMD_ACTION_PARAM_WIDTH  8U
#pragma pack(push, 1)

/**
 * @brief 底盘控制指令数据结构体
 * 
 * PID: 0x01
 * 方向: pc_to_mcu
 */
struct CHASSIS_CTRL_t {
    int16_t speed_mps;  /**< 速度大小，单位: m/s * 1000 */
    int16_t direction_cdeg;  /**< 速度方向，单位: cdeg */
    int16_t yaw_rate_radps;  /**< 旋转速度，单位: rad/s * 1000 */
    int16_t heading_cdeg;  /**< 目标朝向，单位: cdeg；在 TARGET_HEADING/FOLLOW_TARGET 模式下使用 */
};

/**
 * @brief 底盘运动状态反馈数据结构体
 * 
 * PID: 0x02
 * 方向: mcu_to_pc
 */
struct CHASSIS_FEEDBACK_t {
    float vx_mps;  /**< X方向速度，单位: m/s */
    float vy_mps;  /**< Y方向速度，单位: m/s */
    float odom_x_mm;  /**< 里程计X坐标，单位: mm */
    float odom_y_mm;  /**< 里程计Y坐标，单位: mm */
};

/**
 * @brief 电机控制指令/反馈数据结构体
 * 
 * PID: 0x03
 * 方向: bidirectional
 */
struct MOTOR_DATA_t {
    float speed_radps;  /**< 电机速度，单位: rad/s */
    float position_rad;  /**< 电机位置，单位: rad */
    float torque_nm;  /**< 电机力矩，单位: Nm */
    uint8_t motor_num;  /**< 电机编号 */
};

/**
 * @brief IMU欧拉角原始数据（deg）数据结构体
 * 
 * PID: 0x04
 * 方向: mcu_to_pc
 */
struct IMU_EULER_t {
    float roll;  /**< 翻滚角，单位: deg */
    float pitch;  /**< 俯仰角，单位: deg */
    float yaw;  /**< 偏航角，单位: deg */
};

/**
 * @brief IMU四元数数据数据结构体
 * 
 * PID: 0x05
 * 方向: mcu_to_pc
 */
struct IMU_QUATERNION_t {
    float q0;  /**< 四元数w */
    float q1;  /**< 四元数x */
    float q2;  /**< 四元数y */
    float q3;  /**< 四元数z */
};

/**
 * @brief 机器人开关量数据结构体
 * 
 * PID: 0x06
 * 方向: pc_to_mcu
 */
struct ROBOT_SWITCH_t {
    uint16_t switch_mask;  /**< 开关掩码，bit0-bit15分别对应16个开关 */
};

/**
 * @brief 系统状态反馈/同步数据结构体
 * 
 * PID: 0x07
 * 方向: mcu_to_pc
 */
struct SYSTEM_STATUS_t {
    uint8_t status_bytes[5];  /**< 控制面原始字节数组 */
};

/**
 * @brief 系统控制命令数据结构体
 * 
 * PID: 0x09
 * 方向: pc_to_mcu
 */
struct SYSTEM_CMD_t {
    uint8_t cmd_bytes[3];  /**< 控制面原始字节数组 */
};


#pragma pack(pop)

/**
 * @brief 数据包处理器接口类
 * 
 * 用户需要继承此类并实现相应的虚函数来处理从MCU接收到的数据包。
 * 每个mcu_to_pc和bidirectional方向的数据包对应一个纯虚函数on{PacketName}。
 */
class IPacketHandler {
public:
    virtual ~IPacketHandler() = default;

    /**
     * @brief 处理CHASSIS_FEEDBACK数据包
     * @param data 解析后的数据结构体
     * 
     * 底盘运动状态反馈
     */
    virtual void onChassisFeedback(const CHASSIS_FEEDBACK_t& data) = 0;
    /**
     * @brief 处理MOTOR_DATA数据包
     * @param data 解析后的数据结构体
     * 
     * 电机控制指令/反馈
     */
    virtual void onMotorData(const MOTOR_DATA_t& data) = 0;
    /**
     * @brief 处理IMU_EULER数据包
     * @param data 解析后的数据结构体
     * 
     * IMU欧拉角原始数据（deg）
     */
    virtual void onImuEuler(const IMU_EULER_t& data) = 0;
    /**
     * @brief 处理IMU_QUATERNION数据包
     * @param data 解析后的数据结构体
     * 
     * IMU四元数数据
     */
    virtual void onImuQuaternion(const IMU_QUATERNION_t& data) = 0;
    /**
     * @brief 处理SYSTEM_STATUS数据包
     * @param data 解析后的数据结构体
     * 
     * 系统状态反馈/同步
     */
    virtual void onSystemStatus(const SYSTEM_STATUS_t& data) = 0;
};

} // namespace mcu_comm

#endif // MCU_COMM_PACKET_HANDLERS_HPP
