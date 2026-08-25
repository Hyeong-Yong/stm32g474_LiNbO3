#include "led.h"
#include "gpio.h"
#include "cli.h"

#ifdef _USE_HW_CLI
static void cliLed(cli_args_t *args)
{
  if (args->argc == 1U && args->isStr(0U, "on"))
  {
    ledOn(_DEF_LED1);
  }
  else if (args->argc == 1U && args->isStr(0U, "off"))
  {
    ledOff(_DEF_LED1);
  }
  else if (args->argc == 1U && args->isStr(0U, "toggle"))
  {
    ledToggle(_DEF_LED1);
  }
  else if (args->argc == 1U && args->isStr(0U, "status"))
  {
    cliPrintf("LED PC6: %s\r\n", ledGetState(_DEF_LED1) ? "on" : "off");
  }
  else
  {
    cliPrintf("led on|off|toggle|status\r\n");
  }
}
#endif

bool ledInit(void)
{
  ledOn(_DEF_LED1);
#ifdef _USE_HW_CLI
  (void)cliAdd("led", cliLed);
#endif
  return true;
}

void ledOn(uint8_t channel) { if (channel == _DEF_LED1) gpioPinWrite(GPIO_LED, true); }
void ledOff(uint8_t channel) { if (channel == _DEF_LED1) gpioPinWrite(GPIO_LED, false); }
void ledToggle(uint8_t channel) { if (channel == _DEF_LED1) gpioPinToggle(GPIO_LED); }
bool ledGetState(uint8_t channel) { return channel == _DEF_LED1 && gpioPinRead(GPIO_LED); }
