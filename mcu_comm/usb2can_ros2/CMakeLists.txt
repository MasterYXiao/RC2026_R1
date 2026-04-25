cmake_minimum_required(VERSION 3.8)
project(usb2can_ros2)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)
find_package(rosidl_default_generators REQUIRED)

rosidl_generate_interfaces(${PROJECT_NAME}
  "msg/CANFrameMsg.msg"
  DEPENDENCIES std_msgs
)

include_directories(
  include
  msg
  SDK
)

add_library(usb_can_sdk SHARED IMPORTED GLOBAL)
set_target_properties(usb_can_sdk PROPERTIES
  IMPORTED_LOCATION "${CMAKE_CURRENT_SOURCE_DIR}/SDK/libusb_can.so"
  INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/SDK"
)

add_library(${PROJECT_NAME}_bridge SHARED
  src/usb2can_bridge.cpp
)
ament_target_dependencies(${PROJECT_NAME}_bridge
  rclcpp
  std_msgs
)
rosidl_get_typesupport_target(cpp_typesupport_target ${PROJECT_NAME} "rosidl_typesupport_cpp")
target_link_libraries(${PROJECT_NAME}_bridge "${cpp_typesupport_target}")
target_link_libraries(${PROJECT_NAME}_bridge usb_can_sdk)

add_executable(usb2can_bridge_node src/usb2can_bridge_node.cpp)
target_link_libraries(usb2can_bridge_node ${PROJECT_NAME}_bridge)
ament_target_dependencies(usb2can_bridge_node rclcpp)

add_executable(usb2can_ros_node src/usb2can_bridge_node.cpp)
target_link_libraries(usb2can_ros_node ${PROJECT_NAME}_bridge)
ament_target_dependencies(usb2can_ros_node rclcpp)

add_executable(usb2can_tx_node src/usb2can_tx_node.cpp)
target_link_libraries(usb2can_tx_node "${cpp_typesupport_target}" usb_can_sdk)
ament_target_dependencies(usb2can_tx_node rclcpp std_msgs)

add_executable(user_node src/usb2can_tx_node.cpp)
target_link_libraries(user_node "${cpp_typesupport_target}" usb_can_sdk)
ament_target_dependencies(user_node rclcpp std_msgs)

install(TARGETS
  ${PROJECT_NAME}_bridge
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION bin
)

install(TARGETS
  usb2can_bridge_node
  usb2can_ros_node
  usb2can_tx_node
  user_node
  DESTINATION lib/${PROJECT_NAME}
)

install(DIRECTORY include/
  DESTINATION include
)

install(DIRECTORY launch
  DESTINATION share/${PROJECT_NAME}
  OPTIONAL
)

install(DIRECTORY SDK
  DESTINATION share/${PROJECT_NAME}
)

install(FILES
  SDK/libusb_can.so
  DESTINATION lib
)

ament_export_include_directories(include)
ament_export_libraries(${PROJECT_NAME}_bridge)
ament_package()
