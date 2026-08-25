#ifndef APP_HW_LED_H_
#define APP_HW_LED_H_

#include "hw_def.h"

bool ledInit(void);
void ledOn(uint8_t channel);
void ledOff(uint8_t channel);
void ledToggle(uint8_t channel);
bool ledGetState(uint8_t channel);

#endif
