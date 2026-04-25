from launch import LaunchDescription
from launch_ros.actions import Node


def generate_launch_description():
    devices = ["USB2CAN0", "USB2CAN1", "USB2CAN2", "USB2CAN3"]
    nodes = [
        Node(
            package="usb2can_ros2",
            executable="usb2can_bridge_node",
            name=f"usb2can_bridge_{device.lower()}",
            output="screen",
            parameters=[{"device": device}],
        )
        for device in devices
    ]
    return LaunchDescription(nodes)
