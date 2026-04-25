from launch import LaunchDescription
from launch_ros.actions import Node


def generate_launch_description():
    return LaunchDescription(
        [
            Node(
                package="usb2can_ros2",
                executable="usb2can_tx_node",
                name="usb2can_tx_node",
                output="screen",
                parameters=[
                    {
                        "device": "USB2CAN0",
                        "channel": 1,
                        "can_id": 0x123,
                        "frame_type": 0,
                        "data_length": 8,
                        "publish_rate_hz": 20,
                        "data": [1, 2, 3, 4, 5, 6, 7, 8],
                    }
                ],
            )
        ]
    )
