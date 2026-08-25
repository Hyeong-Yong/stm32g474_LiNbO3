#include "cdc.h"

#ifdef _USE_HW_CDC
#include "usb/usb_cdc/usbd_cdc_if.h"

static bool is_init = false;

bool cdcInit(void)
{
  is_init = cdcIfInit();
  return is_init;
}

bool cdcIsInit(void)
{
  return is_init;
}

bool cdcIsConnect(void)
{
  return cdcIfIsConnected();
}

uint32_t cdcAvailable(void)
{
  return cdcIfAvailable();
}

uint8_t cdcRead(void)
{
  return cdcIfRead();
}

uint32_t cdcWrite(const uint8_t *data, uint32_t length)
{
  return cdcIfWrite(data, length);
}

uint32_t cdcGetBaud(void)
{
  return cdcIfGetBaud();
}

uint8_t cdcGetType(void)
{
  return cdcIfGetType();
}

#endif
