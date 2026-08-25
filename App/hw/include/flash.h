#ifndef APP_HW_FLASH_H_
#define APP_HW_FLASH_H_

#include "hw_def.h"

bool flashInit(void);
uint32_t flashGetStartAddress(void);
uint32_t flashGetSize(void);
bool flashRead(uint32_t address, uint8_t *data, uint32_t length);
bool flashWrite(uint32_t address, const uint8_t *data, uint32_t length);
bool flashErase(uint32_t address, uint32_t length);

#endif
