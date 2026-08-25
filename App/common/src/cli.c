#include "cli.h"

#ifdef _USE_HW_CLI
#include "uart.h"

typedef struct
{
  const char *name;
  void (*handler)(cli_args_t *args);
} cli_command_t;

typedef struct
{
  char line_buffer[HW_CLI_LINE_BUF_MAX];
  uint32_t line_length;
  bool previous_was_cr;
} cli_port_state_t;

static cli_command_t commands[HW_CLI_CMD_LIST_MAX];
static uint32_t command_count;
static uint8_t cli_channel;
static cli_port_state_t port_state[HW_UART_MAX_CH];
static cli_args_t active_args;
static bool cli_initialized;

static int32_t getData(uint8_t index)
{
  return index < active_args.argc ? (int32_t)strtol(active_args.argv[index], NULL, 0) : 0;
}

static float getFloat(uint8_t index)
{
  return index < active_args.argc ? strtof(active_args.argv[index], NULL) : 0.0F;
}

static char *getStr(uint8_t index)
{
  return index < active_args.argc ? active_args.argv[index] : NULL;
}

static bool isStr(uint8_t index, const char *text)
{
  return text != NULL && index < active_args.argc && strcmp(active_args.argv[index], text) == 0;
}

static void printPrompt(void)
{
  cliPrintf("stm32g474> ");
}

static void runLine(char *line)
{
  char *argv[HW_CLI_ARG_MAX];
  uint16_t argc = 0U;
  char *token = strtok(line, " \t");

  while (token != NULL && argc < HW_CLI_ARG_MAX)
  {
    argv[argc++] = token;
    token = strtok(NULL, " \t");
  }
  if (argc == 0U)
  {
    return;
  }

  if (strcmp(argv[0], "help") == 0)
  {
    cliPrintf("commands:\r\n");
    for (uint32_t i = 0U; i < command_count; i++)
    {
      cliPrintf("  %s\r\n", commands[i].name);
    }
    return;
  }

  for (uint32_t i = 0U; i < command_count; i++)
  {
    if (strcmp(argv[0], commands[i].name) == 0)
    {
      active_args.argc = (uint16_t)(argc - 1U);
      active_args.argv = &argv[1];
      commands[i].handler(&active_args);
      return;
    }
  }
  cliPrintf("unknown command: %s (type help)\r\n", argv[0]);
}

bool cliInit(void)
{
  if (cli_initialized)
  {
    return true;
  }
  command_count = 0U;
  cli_channel = _DEF_UART1;
  memset(port_state, 0, sizeof(port_state));
  active_args.getData = getData;
  active_args.getFloat = getFloat;
  active_args.getStr = getStr;
  active_args.isStr = isStr;
  cli_initialized = true;
  return true;
}

bool cliOpen(uint8_t channel, uint32_t baud)
{
  cli_channel = channel;
  if (!uartOpen(channel, baud))
  {
    return false;
  }
  printPrompt();
  return true;
}

bool cliAdd(const char *command, void (*handler)(cli_args_t *args))
{
  if (!cli_initialized || command == NULL || handler == NULL ||
      command_count >= HW_CLI_CMD_LIST_MAX)
  {
    return false;
  }
  commands[command_count].name = command;
  commands[command_count].handler = handler;
  command_count++;
  return true;
}

bool cliMain(void)
{
  for (uint8_t source = 0U; source < HW_UART_MAX_CH; source++)
  {
    cli_port_state_t *state = &port_state[source];
    while (uartAvailable(source) > 0U)
    {
      cli_channel = source;
      uint8_t ch = uartRead(source);
      if (ch == '\n' && state->previous_was_cr)
      {
        state->previous_was_cr = false;
        continue;
      }
      if (ch == '\r' || ch == '\n')
      {
        state->previous_was_cr = ch == '\r';
        if (state->line_length > 0U)
        {
          cliWrite((const uint8_t *)"\r\n", 2U);
          state->line_buffer[state->line_length] = '\0';
          runLine(state->line_buffer);
          state->line_length = 0U;
        }
        printPrompt();
      }
      else if ((ch == 0x08U || ch == 0x7FU) && state->line_length > 0U)
      {
        state->previous_was_cr = false;
        state->line_length--;
        cliWrite((const uint8_t *)"\b \b", 3U);
      }
      else if (ch >= 0x20U && ch < 0x7FU &&
               state->line_length < (sizeof(state->line_buffer) - 1U))
      {
        state->previous_was_cr = false;
        state->line_buffer[state->line_length++] = (char)ch;
        cliWrite(&ch, 1U);
      }
    }
  }
  return true;
}

void cliLogo(void)
{
  cliPrintf("\r\nSTM32G474 firmware - 170 MHz, HW FPU\r\n");
  cliPrintf("type help for commands\r\n");
}

void cliPrintf(const char *format, ...)
{
  char buffer[256];
  va_list args;
  va_start(args, format);
  int length = vsnprintf(buffer, sizeof(buffer), format, args);
  va_end(args);
  if (length > 0)
  {
    uint32_t tx_length = (uint32_t)length;
    if (tx_length >= sizeof(buffer))
    {
      tx_length = sizeof(buffer) - 1U;
    }
    cliWrite((const uint8_t *)buffer, tx_length);
  }
}

bool cliKeepLoop(void)
{
  if (uartAvailable(cli_channel) == 0U)
  {
    return true;
  }
  (void)uartRead(cli_channel);
  return false;
}

uint32_t cliAvailable(void) { return uartAvailable(cli_channel); }
uint8_t cliRead(void) { return uartRead(cli_channel); }
uint32_t cliWrite(const uint8_t *data, uint32_t length) { return uartWrite(cli_channel, data, length); }
uint8_t cliGetPort(void) { return cli_channel; }

#endif
