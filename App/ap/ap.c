#include "ap.h"

void apInit(void)
{
  /* Keep the USB CDC port exclusively for the LiNbO3 binary protocol. */
  (void)cliOpen(_DEF_UART2, 115200U);
  cliLogo();
  (void)LiNbO3Init();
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

    //LiNbO3Update();
    cliMain();
  }
}
