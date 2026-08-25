#ifndef APP_COMMON_DEF_H_
#define APP_COMMON_DEF_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#define _DEF_UART1      0U
#define _DEF_UART2      1U
#define _DEF_SPI1       0U
#define _DEF_LED1       0U
#define _DEF_BUTTON1    0U
#define _DEF_GALVANO1   0U

#define _DEF_LOW        0U
#define _DEF_HIGH       1U
#define _DEF_RESET      0U
#define _DEF_SET        1U

static inline uint32_t constrain_u32(uint32_t value, uint32_t low, uint32_t high)
{
  return value < low ? low : (value > high ? high : value);
}

static inline int32_t constrain_s32(int32_t value, int32_t low, int32_t high)
{
  return value < low ? low : (value > high ? high : value);
}

#endif
