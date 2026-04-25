# MCU_ONE

## 当前快照

- 设备 MID：`0x05`
- 所属工程：`RSCF_C`
- MCU：`STM32F407IGHx`
- 主通信类型：`serial`
- STM32 串口实例：`USART1`
- 开发板接口丝印：`UART2`
- 引脚：`PA9 TX` / `PB7 RX`
- 波特率：`115200`
- 推荐主机串口路径：`/dev/serial/by-id/usb-NCUEmbedded_Virtual_ComPort_347D38553133-if00`

## 说明

- 该设备快照对应当前 C 板 MCU 间通信配置。
- C 板外壳丝印 `UART2` 实际映射为 `USART1`，使用时不要再套用旧板卡的串口配置。
