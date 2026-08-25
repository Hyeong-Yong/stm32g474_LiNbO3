#ifndef APP_HW_CDC_H_
#define APP_HW_CDC_H_

#include "hw_def.h"

#ifdef _USE_HW_CDC

bool cdcInit(void);
bool cdcIsInit(void);
bool cdcIsConnect(void);
uint32_t cdcAvailable(void);
uint8_t cdcRead(void);
uint32_t cdcWrite(const uint8_t *data, uint32_t length);
uint32_t cdcGetBaud(void);
uint8_t cdcGetType(void);

#endif

#endif
