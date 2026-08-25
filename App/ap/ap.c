#include "ap.h"

void apInit(void)
{
  (void)cliOpen(_DEF_UART1, 115200U);
  cliLogo();
}

void apMain(void)
{
  uint32_t led_time = millis();

  while (1)
  {
    if ((millis() - led_time) >= 500U)
    {
      led_time = millis();
      ledToggle(_DEF_LED1);
    }

    cliMain();
  }
}
