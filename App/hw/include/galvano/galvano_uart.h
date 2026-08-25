#ifndef APP_HW_GALVANO_UART_H_
#define APP_HW_GALVANO_UART_H_

#include "hw_def.h"

bool galvanoUartOpen(uint32_t baud);
bool galvanoUartClose(void);
uint32_t galvanoUartAvailable(void);
uint8_t galvanoUartRead(void);
uint32_t galvanoUartWrite(const uint8_t *data, uint32_t length);

#endif
