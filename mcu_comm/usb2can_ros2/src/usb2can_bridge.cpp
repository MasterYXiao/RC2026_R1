#include "usb2can_ros2/usb2can_bridge.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <utility>

#include "usb_can.h"

namespace usb2can_ros2 {

namespace {

constexpr int kReadTimeoutUs = 1000;

}  // namespace

Usb2CanBridgeNode::Usb2CanBridgeNode(const rclcpp::NodeOptions & options)
: Node("usb2can_bridge_node", options),
  handler_(-1),
  rx_count_(0U),
  tx_count_(0U)
{
  device_ = this->declare_parameter<std::string>("device", "USB2CAN0");
  device_path_ = normalizeDevicePath(device_);

  const std::string topic_stem = topicStemFromDevice(device_);
  const std::string tx_topic = "/" + topic_stem + "/can_tx";
  const std::string rx_topic = "/" + topic_stem + "/can_rx";

  handler_ = openUSBCAN(device_path_.c_str());
  if (handler_ < 0) {
    RCLCPP_FATAL(
      this->get_logger(), "Failed to open USB2CAN device '%s' via '%s'",
      device_.c_str(), device_path_.c_str());
    throw std::runtime_error("openUSBCAN failed");
  }

  sub_ = this->create_subscription<usb2can_ros2::msg::CANFrameMsg>(
    tx_topic, 1000,
    std::bind(&Usb2CanBridgeNode::handleTx, this, std::placeholders::_1));
  pub_ = this->create_publisher<usb2can_ros2::msg::CANFrameMsg>(rx_topic, 1000);
  timer_ = this->create_wall_timer(
    std::chrono::microseconds(kReadTimeoutUs),
    std::bind(&Usb2CanBridgeNode::pollRx, this));

  RCLCPP_INFO(
    this->get_logger(), "USB2CAN bridge ready: device=%s path=%s tx_topic=%s rx_topic=%s",
    device_.c_str(), device_path_.c_str(), tx_topic.c_str(), rx_topic.c_str());
}

Usb2CanBridgeNode::~Usb2CanBridgeNode()
{
  closeDevice();
}

void Usb2CanBridgeNode::handleTx(const usb2can_ros2::msg::CANFrameMsg::SharedPtr msg)
{
  FrameInfo frame_info {};
  std::array<uint8_t, 8> frame_data {};

  frame_info.canID = msg->can_id;
  frame_info.frameType = msg->frame_type;
  frame_info.dataLength = static_cast<uint8_t>(std::min<uint8_t>(msg->data_length, 8U));
  std::copy_n(msg->data.begin(), frame_info.dataLength, frame_data.begin());

  const int32_t ret = sendUSBCAN(handler_, msg->channel, &frame_info, frame_data.data());
  if (ret < 0) {
    RCLCPP_ERROR(
      this->get_logger(), "sendUSBCAN failed: device=%s channel=%u can_id=0x%03X len=%u",
      device_.c_str(), msg->channel, msg->can_id, frame_info.dataLength);
    return;
  }

  tx_count_++;
  if ((tx_count_ % 100U) == 0U) {
    RCLCPP_INFO(
      this->get_logger(), "tx_count=%lu device=%s channel=%u can_id=0x%03X",
      static_cast<unsigned long>(tx_count_), device_.c_str(), msg->channel, msg->can_id);
  }
}

void Usb2CanBridgeNode::pollRx()
{
  usb2can_ros2::msg::CANFrameMsg frame;
  FrameInfo frame_info {};
  std::array<uint8_t, 8> frame_data {};
  const int32_t ret = readUSBCAN(
    handler_, &frame.channel, &frame_info, frame_data.data(), kReadTimeoutUs);

  if (ret < 0) {
    return;
  }

  frame.can_id = frame_info.canID;
  frame.frame_type = frame_info.frameType;
  frame.data_length = frame_info.dataLength;
  std::copy(frame_data.begin(), frame_data.end(), frame.data.begin());
  pub_->publish(frame);

  rx_count_++;
  if ((rx_count_ % 100U) == 0U) {
    RCLCPP_INFO(
      this->get_logger(), "rx_count=%lu device=%s channel=%u can_id=0x%03X",
      static_cast<unsigned long>(rx_count_), device_.c_str(), frame.channel, frame.can_id);
  }
}

std::string Usb2CanBridgeNode::normalizeDevicePath(const std::string & device) const
{
  if (device.rfind("/dev/", 0U) == 0U) {
    return device;
  }
  return "/dev/" + device;
}

std::string Usb2CanBridgeNode::topicStemFromDevice(const std::string & device) const
{
  const std::string path = normalizeDevicePath(device);
  const std::string::size_type pos = path.find_last_of('/');
  if (pos == std::string::npos) {
    return path;
  }
  return path.substr(pos + 1U);
}

void Usb2CanBridgeNode::closeDevice()
{
  if (handler_ >= 0) {
    (void)closeUSBCAN(handler_);
    handler_ = -1;
  }
}

}  // namespace usb2can_ros2
