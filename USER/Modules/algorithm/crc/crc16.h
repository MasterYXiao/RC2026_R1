#ifndef __CRC16_H
#define __CRC16_H
#include "main.h"

#define CRC_START_16 0xFFFF
#define CRC_START_MODBUS 0xFFFF
#define CRC_POLY_16 0xA001

uint16_t crc_16(const uint8_t *input_str, uint16_t num_bytes);
uint16_t crc_modbus(const uint8_t *input_str, uint16_t num_bytes);
uint16_t update_crc_16(uint16_t crc, uint8_t c);
void init_crc16_tab(void);

/**
 * @brief  对任意数据块进行零拷贝的CRC16计算（极限性能）
 * @param  pData: 指向待计算数据的指针
 * @param  Size:  待计算数据的字节数
 * @retval uint16_t: 计算出的CRC16值
 */
uint16_t Calculate_CRC16(const uint8_t* pData, uint32_t Size);

#endif
