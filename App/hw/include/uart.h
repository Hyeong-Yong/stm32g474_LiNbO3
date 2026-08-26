#ifndef APP_HW_UART_H_
#define APP_HW_UART_H_

#include "hw_def.h"

bool uartInit(void);
bool uartOpen(uint8_t channel, uint32_t baud);
bool uartClose(uint8_t channel);
bool uartIsOpen(uint8_t channel);
uint32_t uartAvailable(uint8_t channel);
uint8_t uartRead(uint8_t channel);
uint32_t uartWrite(uint8_t channel, const uint8_t *data, uint32_t length);
uint32_t uartPrintf(uint8_t ch, const char *fmt, ...);
uint32_t uartGetBaud(uint8_t channel);

#endif
