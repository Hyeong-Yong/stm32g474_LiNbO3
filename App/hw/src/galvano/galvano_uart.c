#include "galvano_uart.h"
#include "uart.h"

bool galvanoUartOpen(uint32_t baud) { return uartOpen(_DEF_UART1, baud); }
bool galvanoUartClose(void) { return uartClose(_DEF_UART1); }
uint32_t galvanoUartAvailable(void) { return uartAvailable(_DEF_UART1); }
uint8_t galvanoUartRead(void) { return uartRead(_DEF_UART1); }
uint32_t galvanoUartWrite(const uint8_t *data, uint32_t length)
{
  return uartWrite(_DEF_UART1, data, length);
}
