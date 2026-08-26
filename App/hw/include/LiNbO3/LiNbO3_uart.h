#ifndef APP_HW_LINBO3_UART_H_
#define APP_HW_LINBO3_UART_H_

#include "hw_def.h"

bool LiNbO3UartInit(void);
bool LiNbO3UartIsConnected(void);
uint32_t LiNbO3UartAvailable(void);
uint8_t LiNbO3UartRead(void);
uint32_t LiNbO3UartWrite(const uint8_t *data, uint32_t length);

#endif
