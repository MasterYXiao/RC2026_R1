
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"
#include "usb_device.h"
#include "usbd_cdc_if.h"
#include "robot.h"
#include "led.h"
// #include <rcl/rcl.h>
// #include <rcl/error_handling.h>
// #include <rclc/rclc.h>
// #include <rclc/executor.h>
// #include "uxr/client/transport.h"
// #include "rmw_microxrcedds_c/config.h"
// #include <rmw_microros/rmw_microros.h>
// #include <std_msgs/msg/int32.h>

#include "bsp_init.h"

// bool cubemx_transport_open(struct uxrCustomTransport * transport);
// bool cubemx_transport_close(struct uxrCustomTransport * transport);
// size_t cubemx_transport_write(struct uxrCustomTransport* transport, const uint8_t * buf, size_t len, uint8_t * err);
// size_t cubemx_transport_read(struct uxrCustomTransport* transport, uint8_t* buf, size_t len, int timeout, uint8_t* err);

// void * microros_allocate(size_t size, void * state);
// void microros_deallocate(void * pointer, void * state);
// void * microros_reallocate(void * pointer, size_t size, void * state);
// void * microros_zero_allocate(size_t number_of_elements, size_t size_of_element, void * state);

extern void MX_USB_DEVICE_Init(void);
extern USBD_HandleTypeDef hUsbDeviceFS;
volatile uint32_t g_rscf_c_bringup_phase = 0U;
volatile uint32_t g_rscf_c_startup_stage = 0U;
extern volatile uint32_t g_robot_init_stage;

void StartDefaultTask(void *argument)
{
  (void)argument;

  /* 默认任务负责接上 CubeMX 骨架与业务启动入口。 */
  g_rscf_c_startup_stage = 1U;
  MX_USB_DEVICE_Init();
  g_rscf_c_startup_stage = 2U;
  osDelay(20);

#if defined(RSCF_C_PROJECT) && RSCF_C_MINIMAL_BRINGUP
  g_rscf_c_startup_stage = 3U;
  BSPInit();
  g_rscf_c_startup_stage = 4U;
  LedStatusInit();
  g_rscf_c_startup_stage = 5U;

  for (;;)
  {
    uint32_t phase = (HAL_GetTick() / 1000U) % 4U;
    g_rscf_c_bringup_phase = phase;
    g_rscf_c_startup_stage = 6U;

    switch (phase)
    {
      case 0U:
        LedStatusSetHealthy(LED_STATUS_FAULT, 1U);
        LedStatusSetHealthy(LED_STATUS_BOOT, 0U);
        LedStatusSetHealthy(LED_STATUS_IMU, 0U);
        LedStatusSetHealthy(LED_STATUS_MOTOR, 0U);
        LedStatusSetHealthy(LED_STATUS_CHASSIS, 0U);
        LedStatusSetHealthy(LED_STATUS_DAEMON, 0U);
        LedStatusSetHealthy(LED_STATUS_ROBOT, 0U);
        LedStatusSetHealthy(LED_STATUS_COMM, 0U);
        break;

      case 1U:
        LedStatusSetHealthy(LED_STATUS_FAULT, 1U);
        LedStatusSetHealthy(LED_STATUS_BOOT, 1U);
        LedStatusSetHealthy(LED_STATUS_IMU, 1U);
        LedStatusSetHealthy(LED_STATUS_MOTOR, 1U);
        LedStatusSetHealthy(LED_STATUS_CHASSIS, 1U);
        LedStatusSetHealthy(LED_STATUS_DAEMON, 1U);
        LedStatusSetHealthy(LED_STATUS_ROBOT, 1U);
        LedStatusSetHealthy(LED_STATUS_COMM, 0U);
        break;

      case 2U:
        LedStatusSetHealthy(LED_STATUS_FAULT, 1U);
        LedStatusSetHealthy(LED_STATUS_BOOT, 1U);
        LedStatusSetHealthy(LED_STATUS_IMU, 1U);
        LedStatusSetHealthy(LED_STATUS_MOTOR, 1U);
        LedStatusSetHealthy(LED_STATUS_CHASSIS, 1U);
        LedStatusSetHealthy(LED_STATUS_DAEMON, 1U);
        LedStatusSetHealthy(LED_STATUS_ROBOT, 1U);
        LedStatusSetHealthy(LED_STATUS_COMM, 1U);
        LedStatusMarkActivity(LED_STATUS_COMM, 200U);
        break;

      default:
        LedStatusSetHealthy(LED_STATUS_FAULT, 1U);
        LedStatusSetHealthy(LED_STATUS_BOOT, 1U);
        LedStatusSetHealthy(LED_STATUS_IMU, 1U);
        LedStatusSetHealthy(LED_STATUS_MOTOR, 0U);
        LedStatusSetHealthy(LED_STATUS_CHASSIS, 0U);
        LedStatusSetHealthy(LED_STATUS_DAEMON, 1U);
        LedStatusSetHealthy(LED_STATUS_ROBOT, 1U);
        LedStatusSetHealthy(LED_STATUS_COMM, 0U);
        break;
    }

    LedStatusRefresh10ms();
    osDelay(10);
  }
#else
  g_rscf_c_startup_stage = 3U;
  RobotInit();
  g_rscf_c_startup_stage = 4U;

  vTaskDelete(NULL);
  for (;;)
  {
    osDelay(1000);
  }
#endif
}
