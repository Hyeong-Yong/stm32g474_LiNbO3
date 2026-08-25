#ifndef APP_COMMON_CRC_H_
#define APP_COMMON_CRC_H_

#include "def.h"

uint16_t crc16_compute(const uint8_t *data, size_t length);

#endif
