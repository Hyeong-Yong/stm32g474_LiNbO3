#include "hw.h"

void hwInit(void)
{
  ledInit();
  cliInit();
  uartInit();
  uartOpen(_DEF_UART1, 115200);
  flashInit();
  gpioInit();
  spiInit();
  (void)spiBegin(_DEF_SPI1);
  
  buttonInit();
  cdcInit();
  usbInit();
  usbBegin(USB_CDC_MODE);
  (void)uartOpen(_DEF_UART2, 115200U);
    
  adcInit();
  dac8562Init();

  logPrintf("\r\n[ Firmware Begin... ]\r\n");
  logPrintf("Booting..Clock\t: %d Mhz\r\n", (int)HAL_RCC_GetSysClockFreq()/1000000);
  logPrintf("\n");
}

void delay(uint32_t ms)
{
  HAL_Delay(ms);
}

uint32_t millis(void)
{
  return HAL_GetTick();
}
