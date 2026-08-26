#include "dac8562.h"
#include "spi.h"
#include "gpio.h"
#include "cli.h"

#define DAC8562_CMD_WRITE_A_UPDATE_A  0x18U
#define DAC8562_CMD_WRITE_B_UPDATE_B  0x19U
#define DAC8562_CMD_GAIN              0x02U
#define DAC8562_CMD_POWER             0x20U
#define DAC8562_CMD_RESET             0x28U
#define DAC8562_CMD_LDAC              0x30U
#define DAC8562_CMD_REFERENCE         0x38U

#define DAC8562_DATA_POWER_AB         0x0003U
#define DAC8562_DATA_RESET_ALL        0x0001U
#define DAC8562_DATA_REFERENCE_ON     0x0001U
#define DAC8562_DATA_GAIN_A1_B1       0x0003U
#define DAC8562_DATA_LDAC_DISABLED    0x0003U

static int32_t voltage_a_mv;
static int32_t voltage_b_mv;

static bool writeFrame(uint8_t command, uint16_t data)
{
  uint8_t frame[3] = {command, (uint8_t)(data >> 8), (uint8_t)data};
  gpioPinWrite(GPIO_DAC8562_SYNC, true);
  bool result = spiTransfer(_DEF_SPI1, frame, NULL, sizeof(frame), 10U);
  gpioPinWrite(GPIO_DAC8562_SYNC, false);
  return result;
}

static uint16_t voltageToCode(int32_t millivolts)
{
  millivolts = constrain_s32(millivolts, -10000, 10000);
  int32_t code = 32768 + (millivolts * 32768) / 10417;
  return (uint16_t)constrain_s32(code, 0, 65535);
}

bool dac8562ConvertVoltage(int32_t millivolts, uint16_t *code)
{
  if (code == NULL || millivolts < -10000 || millivolts > 10000)
  {
    return false;
  }
  *code = voltageToCode(millivolts);
  return true;
}

#ifdef _USE_HW_CLI
static void cliDac8562(cli_args_t *args)
{
  if (args->argc == 1U && args->isStr(0U, "init"))
  {
    cliPrintf("DAC8562 init: %s\r\n", dac8562Init() ? "OK" : "FAIL");
  }
  else if (args->argc == 1U && args->isStr(0U, "zero"))
  {
    cliPrintf("DAC8562 zero: %s\r\n", dac8562WriteVoltageAB(0) ? "OK" : "FAIL");
  }
  else if (args->argc == 1U && args->isStr(0U, "get"))
  {
    cliPrintf("DAC8562 A=%ld mV B=%ld mV\r\n",
              (long)voltage_a_mv, (long)voltage_b_mv);
  }
  else if (args->argc == 3U && args->isStr(0U, "set"))
  {
    int32_t millivolts = args->getData(2U);
    bool result = false;
    if (args->isStr(1U, "a")) result = dac8562WriteVoltageA(millivolts);
    else if (args->isStr(1U, "b")) result = dac8562WriteVoltageB(millivolts);
    else if (args->isStr(1U, "ab")) result = dac8562WriteVoltageAB(millivolts);
    cliPrintf("DAC8562 set: %s\r\n", result ? "OK" : "FAIL");
  }
  else if (args->argc == 3U && args->isStr(0U, "raw"))
  {
    uint8_t channel = args->isStr(1U, "b") ? 1U : 0U;
    cliPrintf("DAC8562 raw: %s\r\n",
              dac8562WriteRaw(channel, (uint16_t)args->getData(2U)) ? "OK" : "FAIL");
  }
  else
  {
    cliPrintf("dac8562 init|zero|get\r\n");
    cliPrintf("dac8562 set a|b|ab <millivolts>\r\n");
    cliPrintf("dac8562 raw a|b <0..65535>\r\n");
  }
}
#endif

bool dac8562Init(void)
{
  gpioPinWrite(GPIO_DAC8562_SYNC, false);
  bool result = spiIsBegin(_DEF_SPI1);
  result = writeFrame(DAC8562_CMD_RESET, DAC8562_DATA_RESET_ALL) && result;
  delay(1U);
  result = writeFrame(DAC8562_CMD_POWER, DAC8562_DATA_POWER_AB) && result;
  result = writeFrame(DAC8562_CMD_REFERENCE, DAC8562_DATA_REFERENCE_ON) && result;
  result = writeFrame(DAC8562_CMD_GAIN, DAC8562_DATA_GAIN_A1_B1) && result;
  result = writeFrame(DAC8562_CMD_LDAC, DAC8562_DATA_LDAC_DISABLED) && result;
  result = dac8562WriteVoltageAB(0) && result;
#ifdef _USE_HW_CLI
  static bool command_added;
  if (!command_added)
  {
    command_added = cliAdd("dac8562", cliDac8562);
  }
#endif
  return result;
}

bool dac8562WriteRaw(uint8_t channel, uint16_t value)
{
  if (channel > 1U) return false;
  return writeFrame(channel == 0U ? DAC8562_CMD_WRITE_A_UPDATE_A
                                  : DAC8562_CMD_WRITE_B_UPDATE_B, value);
}

bool dac8562WriteVoltageA(int32_t millivolts)
{
  if (millivolts < -10000 || millivolts > 10000) return false;
  bool result = dac8562WriteRaw(0U, voltageToCode(millivolts));
  if (result) voltage_a_mv = millivolts;
  return result;
}

bool dac8562WriteVoltageB(int32_t millivolts)
{
  if (millivolts < -10000 || millivolts > 10000) return false;
  bool result = dac8562WriteRaw(1U, voltageToCode(millivolts));
  if (result) voltage_b_mv = millivolts;
  return result;
}

bool dac8562WriteVoltageAB(int32_t millivolts)
{
  bool result_a = dac8562WriteVoltageA(millivolts);
  bool result_b = dac8562WriteVoltageB(millivolts);
  return result_a && result_b;
}

int32_t dac8562GetVoltageA(void) { return voltage_a_mv; }
int32_t dac8562GetVoltageB(void) { return voltage_b_mv; }
