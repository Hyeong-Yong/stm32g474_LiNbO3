#ifndef APP_HW_ADC_H_
#define APP_HW_ADC_H_

#include "hw_def.h"

bool adcInit(void);
bool adcRestartCapture(void);
bool adcIsInit(void);
const volatile uint16_t *adcGetBuffer(void);
uint32_t adcGetBufferLength(void);
uint16_t adcGetAverageRaw(void);
uint16_t adcGetMinRaw(void);
uint16_t adcGetMaxRaw(void);
float adcGetVoltage(void);
uint32_t adcGetSequenceCount(void);

#endif
