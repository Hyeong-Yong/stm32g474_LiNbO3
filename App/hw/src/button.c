#include "button.h"
#include "gpio.h"
#include "cli.h"

#ifdef _USE_HW_CLI
static void cliButton(cli_args_t *args)
{
  if (args->argc == 1U && args->isStr(0U, "read"))
  {
    cliPrintf("BUTTON PC13: %s\r\n", buttonGetPressed(_DEF_BUTTON1) ? "pressed" : "released");
  }
  else if (args->argc >= 1U && args->isStr(0U, "show"))
  {
    uint32_t period = args->argc >= 2U ? (uint32_t)args->getData(1U) : 100U;
    if (period < 10U) period = 10U;
    cliPrintf("button monitor; press any key to stop\r\n");
    while (cliKeepLoop())
    {
      cliPrintf("%u\r\n", buttonGetPressed(_DEF_BUTTON1) ? 1U : 0U);
      delay(period);
    }
  }
  else
  {
    cliPrintf("button read|show [period_ms]\r\n");
  }
}
#endif

bool buttonInit(void)
{
#ifdef _USE_HW_CLI
  (void)cliAdd("button", cliButton);
#endif
  return true;
}

bool buttonGetPressed(uint8_t channel)
{
  return channel == _DEF_BUTTON1 && gpioPinRead(GPIO_BUTTON);
}
