#include "uart.h"
#include "cdc.h"

extern UART_HandleTypeDef huart1;

typedef struct
{
  bool open;
  uint32_t baud;
  bool rx_cached;
  uint8_t rx_data;
} uart_entry_t;

static uart_entry_t uart_table[HW_UART_MAX_CH];

bool uartInit(void)
{
  memset(uart_table, 0, sizeof(uart_table));
  return true;
}

bool uartOpen(uint8_t channel, uint32_t baud)
{
  if (channel >= HW_UART_MAX_CH)
  {
    return false;
  }

  switch (channel)
  {
    case _DEF_UART1:
      if (huart1.Init.BaudRate != baud)
      {
        huart1.Init.BaudRate = baud;
        if (HAL_UART_Init(&huart1) != HAL_OK)
        {
          return false;
        }
      }
      break;

    case _DEF_UART2:
      if (!cdcIsInit() && !cdcInit())
      {
        return false;
      }
      break;

    default:
      return false;
  }

  uart_table[channel].baud = baud;
  uart_table[channel].open = true;
  uart_table[channel].rx_cached = false;
  return true;
}

bool uartClose(uint8_t channel)
{
  if (channel >= HW_UART_MAX_CH) return false;
  uart_table[channel].open = false;
  return true;
}

bool uartIsOpen(uint8_t channel)
{
  return channel < HW_UART_MAX_CH && uart_table[channel].open;
}

uint32_t uartAvailable(uint8_t channel)
{
  if (!uartIsOpen(channel)) return 0U;
  switch (channel)
  {
    case _DEF_UART1:
      if (!uart_table[channel].rx_cached &&
          HAL_UART_Receive(&huart1, &uart_table[channel].rx_data, 1U, 0U) == HAL_OK)
      {
        uart_table[channel].rx_cached = true;
      }
      return uart_table[channel].rx_cached ? 1U : 0U;

    case _DEF_UART2:
      return cdcAvailable();

    default:
      return 0U;
  }
}

uint8_t uartRead(uint8_t channel)
{
  if (!uartIsOpen(channel)) return 0U;
  switch (channel)
  {
    case _DEF_UART1:
      if (uartAvailable(channel) == 0U) return 0U;
      uart_table[channel].rx_cached = false;
      return uart_table[channel].rx_data;

    case _DEF_UART2:
      return cdcRead();

    default:
      return 0U;
  }
}

uint32_t uartWrite(uint8_t channel, const uint8_t *data, uint32_t length)
{
  if (!uartIsOpen(channel) || data == NULL || length == 0U) return 0U;
  switch (channel)
  {
    case _DEF_UART1:
    {
      uint32_t written = 0U;
      while (written < length)
      {
        uint32_t remaining = length - written;
        uint16_t chunk = remaining > UINT16_MAX ? UINT16_MAX : (uint16_t)remaining;
        if (HAL_UART_Transmit(&huart1, (uint8_t *)&data[written], chunk, 100U) != HAL_OK)
        {
          break;
        }
        written += chunk;
      }
      return written;
    }

    case _DEF_UART2:
      return cdcWrite(data, length);

    default:
      return 0U;
  }
}
uint32_t uartPrintf(uint8_t ch, const char *fmt, ...)
{
  char buf[256];
  va_list args;
  int len;
  uint32_t ret;

  va_start(args, fmt);
  len = vsnprintf(buf, sizeof(buf), fmt, args);

  va_end(args);

  if (len <= 0)
  {
    return 0;
  }
  if ((size_t)len >= sizeof(buf))
  {
    len = sizeof(buf) - 1;
  }

  ret = uartWrite(ch, (uint8_t *)buf, (uint32_t)len);


  return ret;
}

uint32_t uartGetBaud(uint8_t channel)
{
  return channel < HW_UART_MAX_CH ? uart_table[channel].baud : 0U;
}
