#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "rclcpp/rclcpp.hpp"
#include "usb_can.h"

namespace {

class Usb2CanTxNode : public rclcpp::Node {
public:
  Usb2CanTxNode()
  : Node("usb2can_tx_node"),
    handler_(-1),
    tx_count_(0U)
  {
    device_ = this->declare_parameter<std::string>("device", "USB2CAN0");
    channel_ = this->declare_parameter<int>("channel", 1);
    can_id_ = this->declare_parameter<int>("can_id", 0x123);
    frame_type_ = this->declare_parameter<int>("frame_type", 0);
    data_length_ = this->declare_parameter<int>("data_length", 8);
    publish_rate_hz_ = this->declare_parameter<int>("publish_rate_hz", 20);
    data_ = this->declare_parameter<std::vector<int64_t>>(
      "data", std::vector<int64_t>{1, 2, 3, 4, 5, 6, 7, 8});

    device_path_ = normalizeDevicePath(device_);
    handler_ = openUSBCAN(device_path_.c_str());
    if (handler_ < 0) {
      RCLCPP_FATAL(
        this->get_logger(), "Failed to open USB2CAN device '%s' via '%s'",
        device_.c_str(), device_path_.c_str());
      throw std::runtime_error("openUSBCAN failed");
    }

    const auto period = std::chrono::duration<double>(1.0 / std::max(1, publish_rate_hz_));
    timer_ = this->create_wall_timer(
      std::chrono::duration_cast<std::chrono::nanoseconds>(period),
      std::bind(&Usb2CanTxNode::tick, this));

    RCLCPP_INFO(
      this->get_logger(),
      "USB2CAN TX node ready: device=%s path=%s channel=%d can_id=0x%03X rate=%dHz",
      device_.c_str(), device_path_.c_str(), channel_, can_id_, publish_rate_hz_);
  }

  ~Usb2CanTxNode() override
  {
    if (handler_ >= 0) {
      (void)closeUSBCAN(handler_);
      handler_ = -1;
    }
  }

private:
  void tick()
  {
    FrameInfo info {};
    std::array<uint8_t, 8> frame_data {};
    const uint8_t length = static_cast<uint8_t>(std::clamp(data_length_, 0, 8));

    info.canID = static_cast<uint32_t>(can_id_ & 0x1fffffff);
    info.frameType = static_cast<uint8_t>(frame_type_ & 0xff);
    info.dataLength = length;

    for (size_t index = 0; index < frame_data.size(); ++index) {
      if (index < data_.size()) {
        frame_data[index] = static_cast<uint8_t>(std::clamp<int64_t>(data_[index], 0, 255));
      }
    }

    const int32_t ret = sendUSBCAN(
      handler_, static_cast<uint8_t>(channel_ & 0xff), &info, frame_data.data());
    if (ret < 0) {
      RCLCPP_ERROR(
        this->get_logger(),
        "sendUSBCAN failed: device=%s channel=%d can_id=0x%03X len=%u",
        device_.c_str(), channel_, can_id_, info.dataLength);
      return;
    }

    tx_count_++;
    if ((tx_count_ % 20U) == 0U) {
      RCLCPP_INFO(
        this->get_logger(), "tx_count=%lu device=%s channel=%d can_id=0x%03X len=%u",
        static_cast<unsigned long>(tx_count_), device_.c_str(), channel_, can_id_, info.dataLength);
    }
  }

  std::string normalizeDevicePath(const std::string & device) const
  {
    if (device.rfind("/dev/", 0U) == 0U) {
      return device;
    }
    return "/dev/" + device;
  }

  int32_t handler_;
  std::string device_;
  std::string device_path_;
  int channel_;
  int can_id_;
  int frame_type_;
  int data_length_;
  int publish_rate_hz_;
  std::vector<int64_t> data_;
  uint64_t tx_count_;
  rclcpp::TimerBase::SharedPtr timer_;
};

}  // namespace

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  auto node = std::make_shared<Usb2CanTxNode>();
  rclcpp::spin(node);
  rclcpp::shutdown();
  return 0;
}
