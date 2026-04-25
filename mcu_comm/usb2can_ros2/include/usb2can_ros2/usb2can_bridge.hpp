#ifndef USB2CAN_ROS2__USB2CAN_BRIDGE_HPP_
#define USB2CAN_ROS2__USB2CAN_BRIDGE_HPP_

#include <cstdint>
#include <string>

#include "rclcpp/rclcpp.hpp"
#include "usb2can_ros2/msg/can_frame_msg.hpp"

namespace usb2can_ros2 {

class Usb2CanBridgeNode : public rclcpp::Node {
public:
  explicit Usb2CanBridgeNode(const rclcpp::NodeOptions & options = rclcpp::NodeOptions());
  ~Usb2CanBridgeNode() override;

private:
  void handleTx(const usb2can_ros2::msg::CANFrameMsg::SharedPtr msg);
  void pollRx();
  std::string normalizeDevicePath(const std::string & device) const;
  std::string topicStemFromDevice(const std::string & device) const;
  void closeDevice();

  int32_t handler_;
  std::string device_;
  std::string device_path_;
  uint64_t rx_count_;
  uint64_t tx_count_;
  rclcpp::Subscription<usb2can_ros2::msg::CANFrameMsg>::SharedPtr sub_;
  rclcpp::Publisher<usb2can_ros2::msg::CANFrameMsg>::SharedPtr pub_;
  rclcpp::TimerBase::SharedPtr timer_;
};

}  // namespace usb2can_ros2

#endif  // USB2CAN_ROS2__USB2CAN_BRIDGE_HPP_
