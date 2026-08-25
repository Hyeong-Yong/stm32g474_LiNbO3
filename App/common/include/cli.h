#ifndef APP_COMMON_CLI_H_
#define APP_COMMON_CLI_H_

#include "hw_def.h"

#ifdef _USE_HW_CLI

typedef struct
{
  uint16_t argc;
  char **argv;
  int32_t (*getData)(uint8_t index);
  float (*getFloat)(uint8_t index);
  char *(*getStr)(uint8_t index);
  bool (*isStr)(uint8_t index, const char *text);
} cli_args_t;

bool cliInit(void);
bool cliOpen(uint8_t channel, uint32_t baud);
bool cliMain(void);
bool cliAdd(const char *command, void (*handler)(cli_args_t *args));
void cliLogo(void);
void cliPrintf(const char *format, ...);
bool cliKeepLoop(void);
uint32_t cliAvailable(void);
uint8_t cliRead(void);
uint32_t cliWrite(const uint8_t *data, uint32_t length);
uint8_t cliGetPort(void);

#endif
#endif
