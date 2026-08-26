#include "LiNbO3_uart.h"
#include "cdc.h"

bool LiNbO3UartInit(void)
{
  return cdcIsInit() || cdcInit();
}

bool LiNbO3UartIsConnected(void)
{
  return cdcIsConnect();
}

uint32_t LiNbO3UartAvailable(void)
{
  return cdcAvailable();
}

uint8_t LiNbO3UartRead(void)
{
  return cdcRead();
}

uint32_t LiNbO3UartWrite(const uint8_t *data, uint32_t length)
{
  return cdcWrite(data, length);
}
