/**
 * @file mcu_comm_node.hpp
 * @brief MCU通信ROS2节点头文件
 * 
 * 该文件由代码生成器自动生成，请勿手动修改。
 * 协议版本: 2.0.0
 */

#ifndef MCU_COMM_NODE_HPP
#define MCU_COMM_NODE_HPP

#include <rclcpp/rclcpp.hpp>
#include <rclcpp_action/rclcpp_action.hpp>
#include <sensor_msgs/msg/imu.hpp>
#include <nav_msgs/msg/odometry.hpp>
#include <geometry_msgs/msg/twist.hpp>
#include <std_msgs/msg/header.hpp>
#include <std_msgs/msg/float32.hpp>

#include "manager/comm_manager.hpp"
#include "protocol/protocol_parser.hpp"
#include "processor/packet_handlers.hpp"
#ifndef MCU_COMM_ENABLE_CAN_TRANSPORT
#define MCU_COMM_ENABLE_CAN_TRANSPORT 0
#endif

#if MCU_COMM_ENABLE_CAN_TRANSPORT
#include "transport/can_transport.hpp"
#endif
#include "transport/serial_transport.hpp"
#include "transport/tcp_transport.hpp"

#include "mcu_comm/msg/chassis_ctrl.hpp"
#include "mcu_comm/msg/chassis_feedback.hpp"
#include "mcu_comm/msg/motor_data.hpp"
#include "mcu_comm/msg/imu_euler.hpp"
#include "mcu_comm/msg/imu_quaternion.hpp"
#include "mcu_comm/msg/robot_switch.hpp"
#include "mcu_comm/msg/system_status.hpp"
#include "mcu_comm/msg/system_cmd.hpp"
#include "mcu_comm/srv/set_ctrl_mode.hpp"
#include "mcu_comm/srv/set_heading_mode.hpp"
#include "mcu_comm/srv/set_velocity_frame.hpp"
#include "mcu_comm/action/step_transition.hpp"
#include "mcu_comm/action/acquire_kfs.hpp"
#include "mcu_comm/action/place_kfs.hpp"

#include <memory>
#include <string>
#include <atomic>
#include <mutex>
#include <condition_variable>
#include <functional>
#include <unordered_map>
#include <vector>

namespace mcu_comm
{

class McuCommNode : public rclcpp::Node, public IPacketHandler
{
public:
    explicit McuCommNode(const rclcpp::NodeOptions& options = rclcpp::NodeOptions());
    ~McuCommNode() override;

    // IPacketHandler interface implementation
    void onChassisFeedback(const CHASSIS_FEEDBACK_t& data) override;
    void onMotorData(const MOTOR_DATA_t& data) override;
    void onImuEuler(const IMU_EULER_t& data) override;
    void onImuQuaternion(const IMU_QUATERNION_t& data) override;
    void onSystemStatus(const SYSTEM_STATUS_t& data) override;

    // 数据包回调函数类型定义
    using CHASSIS_FEEDBACKCallback = std::function<void(const nav_msgs::msg::Odometry& data)>;
    using MOTOR_DATACallback = std::function<void(const msg::MotorData& data)>;
    using IMU_EULERCallback = std::function<void(const sensor_msgs::msg::Imu& data)>;
    using IMU_QUATERNIONCallback = std::function<void(const msg::ImuQuaternion& data)>;
    using SYSTEM_STATUSCallback = std::function<void(const msg::SystemStatus& data)>;
    using StepTransitionAction = action::StepTransition;
    using StepTransitionGoalHandle = rclcpp_action::ServerGoalHandle<StepTransitionAction>;
    using AcquireKfsAction = action::AcquireKfs;
    using AcquireKfsGoalHandle = rclcpp_action::ServerGoalHandle<AcquireKfsAction>;
    using PlaceKfsAction = action::PlaceKfs;
    using PlaceKfsGoalHandle = rclcpp_action::ServerGoalHandle<PlaceKfsAction>;

    // 注册数据包回调函数
    void registerCHASSIS_FEEDBACKCallback(const CHASSIS_FEEDBACKCallback& callback);
    void unregisterCHASSIS_FEEDBACKCallbacks();
    void registerMOTOR_DATACallback(const MOTOR_DATACallback& callback);
    void unregisterMOTOR_DATACallbacks();
    void registerIMU_EULERCallback(const IMU_EULERCallback& callback);
    void unregisterIMU_EULERCallbacks();
    void registerIMU_QUATERNIONCallback(const IMU_QUATERNIONCallback& callback);
    void unregisterIMU_QUATERNIONCallbacks();
    void registerSYSTEM_STATUSCallback(const SYSTEM_STATUSCallback& callback);
    void unregisterSYSTEM_STATUSCallbacks();

private:
    // 参数
    std::string transport_type_{"serial"};
    std::string fallback_transport_type_{"serial"};
    std::string port_name_;
    int baud_rate_{115200};
    std::string tcp_host_{"192.168.1.10"};
    int tcp_port_{8899};
    int tcp_timeout_ms_{1000};
    bool tcp_no_delay_{true};
#if MCU_COMM_ENABLE_CAN_TRANSPORT
    std::string can_device_path_{"/dev/ttyACM1"};
    int can_channel_{ 1 };
    int can_tx_id_{ 0x301 };
    int can_rx_id_{ 0x302 };
    int can_read_timeout_us_{ 10000 };
#endif
    int timeout_ms_{1000};
    int device_mid_{ 3 };
    bool auto_reconnect_{true};
    int reconnect_interval_ms_{2000};
    bool debug_enabled_{false};
    std::string imu_frame_id_{"imu_link"};
    std::string odom_frame_id_{"odom"};
    std::string child_frame_id_{"base_link"};
    double status_publish_rate_{1.0};
    double heartbeat_rate_{1.0};
    double cmd_send_rate_{ 100 };

    // 状态
    std::atomic<bool> connected_{false};
    std::atomic<bool> should_reconnect_{false};
    std::atomic<bool> shutting_down_{false};
    std::mutex mutex_;

    // 通信组件
    std::shared_ptr<ProtocolParser> parser_;
    std::shared_ptr<CommManager> comm_manager_;
    std::shared_ptr<ITransport> transport_;

    // 发布者
    rclcpp::Publisher<nav_msgs::msg::Odometry>::SharedPtr chassis_feedback_publisher_;
    rclcpp::Publisher<msg::MotorData>::SharedPtr motor_data_publisher_;
    rclcpp::Publisher<sensor_msgs::msg::Imu>::SharedPtr imu_euler_publisher_;
    rclcpp::Publisher<msg::ImuQuaternion>::SharedPtr imu_quaternion_publisher_;
    rclcpp::Publisher<msg::SystemStatus>::SharedPtr system_status_publisher_;
    rclcpp::Publisher<std_msgs::msg::Header>::SharedPtr status_publisher_;

    // 订阅者
    rclcpp::Subscription<geometry_msgs::msg::Twist>::SharedPtr cmd_vel_subscriber_;
    rclcpp::Subscription<std_msgs::msg::Float32>::SharedPtr heading_target_subscriber_;

    // 定时器
    rclcpp::TimerBase::SharedPtr status_timer_;
    rclcpp::TimerBase::SharedPtr reconnect_timer_;
    rclcpp::TimerBase::SharedPtr cmd_send_timer_;

    // 最新底盘控制命令缓存
    geometry_msgs::msg::Twist latest_cmd_vel_{};
    bool latest_cmd_vel_valid_{false};
    float latest_heading_target_deg_{0.0f};
    std::mutex cmd_vel_mutex_;

    // 回调存储容器
    std::vector<CHASSIS_FEEDBACKCallback> chassis_feedback_callbacks_;
    std::mutex chassis_feedback_callbacks_mutex_;
    std::vector<MOTOR_DATACallback> motor_data_callbacks_;
    std::mutex motor_data_callbacks_mutex_;
    std::vector<IMU_EULERCallback> imu_euler_callbacks_;
    std::mutex imu_euler_callbacks_mutex_;
    std::vector<IMU_QUATERNIONCallback> imu_quaternion_callbacks_;
    std::mutex imu_quaternion_callbacks_mutex_;
    std::vector<SYSTEM_STATUSCallback> system_status_callbacks_;
    std::mutex system_status_callbacks_mutex_;

    // 控制面事务状态
    std::mutex control_plane_mutex_;
    std::condition_variable control_plane_cv_;
    msg::SystemStatus latest_system_status_{};
    bool latest_system_status_valid_{false};
    bool pending_service_active_{false};
    bool pending_service_done_{false};
    uint8_t pending_service_id_{0U};
    uint8_t pending_service_ticket_{0U};
    uint8_t pending_service_result_{0U};
    uint8_t next_service_ticket_{1U};
    bool action_active_{false};
    bool active_action_acknowledged_{false};
    uint8_t active_action_id_{0U};
    uint8_t active_action_ticket_{0U};
    uint8_t active_action_state_{0U};
    uint8_t active_action_result_{0U};
    uint8_t active_action_progress_{0U};
    uint8_t next_action_ticket_{1U};
    static constexpr uint8_t kControlPlaneMaxRetryCount_{3U};

    // ROS2 service / action 服务器
    rclcpp::Service<srv::SetCtrlMode>::SharedPtr set_ctrl_mode_service_;
    rclcpp::Service<srv::SetHeadingMode>::SharedPtr set_heading_mode_service_;
    rclcpp::Service<srv::SetVelocityFrame>::SharedPtr set_velocity_frame_service_;
    rclcpp_action::Server<action::StepTransition>::SharedPtr step_transition_action_server_;
    std::shared_ptr<StepTransitionGoalHandle> step_transition_goal_handle_;
    rclcpp_action::Server<action::AcquireKfs>::SharedPtr acquire_kfs_action_server_;
    std::shared_ptr<AcquireKfsGoalHandle> acquire_kfs_goal_handle_;
    rclcpp_action::Server<action::PlaceKfs>::SharedPtr place_kfs_action_server_;
    std::shared_ptr<PlaceKfsGoalHandle> place_kfs_goal_handle_;

    // 初始化函数
    void initializeParameters();
    void initializeCommunication();
    void initializePublishersSubscribers();
    void initializeTimers();

    // 回调函数
    void onConnectionStatusChanged(bool connected);
    void onError(const std::string& error);
    void onVelocityCommand(const geometry_msgs::msg::Twist::SharedPtr msg);
    void onHeadingTarget(const std_msgs::msg::Float32::SharedPtr msg);
    void onCommandSendTimer();
    void onStatusTimer();
    void onReconnectTimer();

    // 回调触发函数
    void invokeCHASSIS_FEEDBACKCallbacks(const nav_msgs::msg::Odometry& data);
    void invokeMOTOR_DATACallbacks(const msg::MotorData& data);
    void invokeIMU_EULERCallbacks(const sensor_msgs::msg::Imu& data);
    void invokeIMU_QUATERNIONCallbacks(const msg::ImuQuaternion& data);
    void invokeSYSTEM_STATUSCallbacks(const msg::SystemStatus& data);

    // 数据解析函数
    void parseImuData(const std::vector<uint8_t>& data, sensor_msgs::msg::Imu& imu_msg);
    void parseOdometryData(const std::vector<uint8_t>& data, nav_msgs::msg::Odometry& odom_msg);
    
    // 大端序数据解析辅助函数
    float beToFloat(const std::vector<uint8_t>& data, size_t offset);
    int16_t beToInt16(const std::vector<uint8_t>& data, size_t offset);
    uint16_t beToUint16(const std::vector<uint8_t>& data, size_t offset);
    int32_t beToInt32(const std::vector<uint8_t>& data, size_t offset);
    uint32_t beToUint32(const std::vector<uint8_t>& data, size_t offset);
    
    // 帧构建函数
    bool buildVelocityCommandFrame(float linear_x, float linear_y, float angular_z,
                                   float heading_target_deg,
                                   std::vector<uint8_t>& frame_data);
    bool buildSystemCmdFrame(const msg::SystemCmd& cmd_msg,
                             std::vector<uint8_t>& frame_data);
    bool sendSystemCmdFrame(const msg::SystemCmd& cmd_msg);
    bool sendServiceRequest(uint8_t service_id, uint8_t service_arg, uint8_t service_ticket);
    bool waitServiceResponse(uint8_t service_id, uint8_t service_ticket, uint8_t& service_result);
    bool sendActionCommand(uint8_t action_id, uint8_t action_cmd, uint8_t action_ticket, uint8_t action_param);
    bool requestServiceWithRetry(uint8_t service_id, uint8_t service_arg, uint8_t service_ticket, uint8_t& service_result);
    bool waitActionAck(uint8_t action_id, uint8_t action_ticket);
    bool startActionWithRetry(uint8_t action_id, uint8_t action_ticket, uint8_t action_param);
    void resetActiveActionState();
    void publishActiveActionFeedback();
    void finalizeActiveAction();
    void handleSetCtrlMode(
        const std::shared_ptr<srv::SetCtrlMode::Request> request,
        std::shared_ptr<srv::SetCtrlMode::Response> response);
    void handleSetHeadingMode(
        const std::shared_ptr<srv::SetHeadingMode::Request> request,
        std::shared_ptr<srv::SetHeadingMode::Response> response);
    void handleSetVelocityFrame(
        const std::shared_ptr<srv::SetVelocityFrame::Request> request,
        std::shared_ptr<srv::SetVelocityFrame::Response> response);
    rclcpp_action::GoalResponse handleStepTransitionGoal(
        const rclcpp_action::GoalUUID& uuid,
        std::shared_ptr<const action::StepTransition::Goal> goal);
    rclcpp_action::CancelResponse handleStepTransitionCancel(
        const std::shared_ptr<StepTransitionGoalHandle> goal_handle);
    void handleStepTransitionAccepted(
        const std::shared_ptr<StepTransitionGoalHandle> goal_handle);
    rclcpp_action::GoalResponse handleAcquireKfsGoal(
        const rclcpp_action::GoalUUID& uuid,
        std::shared_ptr<const action::AcquireKfs::Goal> goal);
    rclcpp_action::CancelResponse handleAcquireKfsCancel(
        const std::shared_ptr<AcquireKfsGoalHandle> goal_handle);
    void handleAcquireKfsAccepted(
        const std::shared_ptr<AcquireKfsGoalHandle> goal_handle);
    rclcpp_action::GoalResponse handlePlaceKfsGoal(
        const rclcpp_action::GoalUUID& uuid,
        std::shared_ptr<const action::PlaceKfs::Goal> goal);
    rclcpp_action::CancelResponse handlePlaceKfsCancel(
        const std::shared_ptr<PlaceKfsGoalHandle> goal_handle);
    void handlePlaceKfsAccepted(
        const std::shared_ptr<PlaceKfsGoalHandle> goal_handle);

    // 重连函数
    void attemptReconnect();
    void startReconnectTimer();
    void stopReconnectTimer();
    bool isPacketEnabledForCurrentDevice(PacketID pid) const;
};

} // namespace mcu_comm

#endif // MCU_COMM_NODE_HPP
