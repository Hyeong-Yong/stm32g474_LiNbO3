#ifndef APP_HW_GPIO_H_
#define APP_HW_GPIO_H_

#include "hw_def.h"

bool gpioInit(void);
void gpioPinWrite(uint8_t channel, bool value);
bool gpioPinRead(uint8_t channel);
void gpioPinToggle(uint8_t channel);

#endif
