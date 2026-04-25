#include "usb2can_ros2/usb2can_bridge.hpp"

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  auto node = std::make_shared<usb2can_ros2::Usb2CanBridgeNode>();
  rclcpp::spin(node);
  rclcpp::shutdown();
  return 0;
}
