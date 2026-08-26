#ifndef APP_HW_DAC8562_H_
#define APP_HW_DAC8562_H_

#include "hw_def.h"

bool dac8562Init(void);
bool dac8562WriteRaw(uint8_t channel, uint16_t value);
bool dac8562ConvertVoltage(int32_t millivolts, uint16_t *code);
bool dac8562WriteVoltageA(int32_t millivolts);
bool dac8562WriteVoltageB(int32_t millivolts);
bool dac8562WriteVoltageAB(int32_t millivolts);
int32_t dac8562GetVoltageA(void);
int32_t dac8562GetVoltageB(void);

#endif
