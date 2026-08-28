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
#define DAC8562_DATA_GAIN_B2_A2           0x0000
#define DAC8562_DATA_GAIN_B2_A1           0x0001
#define DAC8562_DATA_GAIN_B1_A2           0x0002
#define DAC8562_DATA_GAIN_B1_A1           0x0003


#define DAC8562_DATA_LDAC_DISABLED    0x0003U

#define DAC8562_SCAN_MIN_MV          (-5000)
#define DAC8562_SCAN_MAX_MV            5000
#define DAC8562_SCAN_STEP_MV            100

static const float ResistorRatio = 4.166667f; /* OPA2277: 100 k-ohm / 24 k-ohm */
static const float Vref = 2.5f;               /* DAC8562 internal reference */
static uint16_t DAC_in = 32768U;

static int32_t voltage_a_mv;
static int32_t voltage_b_mv;

static bool dac8562_transfer8(uint8_t data)
{
  uint8_t rx_data = 0U;
  return spiTransfer(_DEF_SPI1, &data, &rx_data, 1U, 100U);
}

static bool dac8562_transfer16(uint16_t data)
{
  uint8_t tx_data[2] = {(uint8_t)(data >> 8), (uint8_t)data};
  uint8_t rx_data[2] = {0U, 0U};
  return spiTransfer(_DEF_SPI1, tx_data, rx_data, 2U, 100U);
}

static bool dac8562_writeReg(uint8_t cmd_byte, uint16_t data_byte)
{
  gpioPinWrite(GPIO_DAC8562_SYNC, true);
  bool result = dac8562_transfer8(cmd_byte);
  result = dac8562_transfer16(data_byte) && result;
  gpioPinWrite(GPIO_DAC8562_SYNC, false);
  return result;
}

static bool dac8562_writeValue(uint8_t cmd_byte, uint8_t mid, uint8_t last)
{
  gpioPinWrite(GPIO_DAC8562_SYNC, true);
  bool result = dac8562_transfer8(cmd_byte);
  result = dac8562_transfer8(last) && result;
  result = dac8562_transfer8(mid) && result;
  gpioPinWrite(GPIO_DAC8562_SYNC, false);
  return result;
}

static bool dac8562_outputValue(uint8_t cmd_byte, uint16_t input)
{
  uint8_t input_mid = (uint8_t)(input >> 8);
  uint8_t input_last = (uint8_t)input;
  return dac8562_writeValue(cmd_byte, input_last, input_mid);
}

static uint16_t voltageToCode(int32_t voltage)
{
  if (voltage > 10 * 1000 || voltage < -10 * 1000)
  {
    return 32768U;
  }

  float f_voltage = (float)voltage / 1000.0f;

  /* Voltage = ResistorRatio * Vref * (2 * DAC_in / 65536 - 1) */
  DAC_in = (uint16_t)(32768 * f_voltage / (ResistorRatio * Vref) + 32768);

  return DAC_in;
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
typedef enum
{
  init = 1,
  x_startToEnd,
  y_stepIncrease,
  x_endToStart
} motionState;

static void dac8562_delayUs(uint32_t delay_us)
{
  if (delay_us == 0U)
  {
    return;
  }

  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

  uint32_t cycles_per_us = HAL_RCC_GetHCLKFreq() / 1000000U;
  uint32_t max_delay_us = UINT32_MAX / cycles_per_us;

  while (delay_us > 0U)
  {
    uint32_t chunk_us = delay_us > max_delay_us ? max_delay_us : delay_us;
    uint32_t wait_cycles = chunk_us * cycles_per_us;
    uint32_t start_cycles = DWT->CYCCNT;
    while ((uint32_t)(DWT->CYCCNT - start_cycles) < wait_cycles)
    {
    }
    delay_us -= chunk_us;
  }
}

static bool dac8562_scan(uint32_t delay_us)
{
  bool result = true;

  while (cliKeepLoop() && result)
  {
    int32_t current_position_x = 0;
    int32_t current_position_y = 0;
    const int32_t start_x = DAC8562_SCAN_MIN_MV;
    const int32_t start_y = DAC8562_SCAN_MIN_MV;
    const int32_t end_x = DAC8562_SCAN_MAX_MV;
    const int32_t end_y = DAC8562_SCAN_MAX_MV;
    const int32_t interval_x = DAC8562_SCAN_STEP_MV;
    const int32_t interval_y = DAC8562_SCAN_STEP_MV;
    motionState state = init;
    bool keep_scan = true;

    while (keep_scan && cliKeepLoop() && result)
    {
      switch (state)
      {
        case init:
          current_position_x = start_x;
          current_position_y = start_y;
          result = dac8562WriteVoltageA(current_position_x);
          dac8562_delayUs(delay_us);
          result = dac8562WriteVoltageB(current_position_y) && result;
          dac8562_delayUs(delay_us);
          state = x_startToEnd;
          break;

        case x_startToEnd:
          current_position_x += interval_x;
          result = dac8562WriteVoltageA(current_position_x);
          dac8562_delayUs(delay_us);
          if (current_position_x == end_x)
          {
            state = y_stepIncrease;
          }
          break;

        case x_endToStart:
          current_position_x -= interval_x;
          result = dac8562WriteVoltageA(current_position_x);
          dac8562_delayUs(delay_us);
          if (current_position_x == start_x)
          {
            state = y_stepIncrease;
          }
          break;

        case y_stepIncrease:
          if (current_position_x == end_x && current_position_y == end_y)
          {
            keep_scan = false;
            break;
          }

          current_position_y += interval_y;
          result = dac8562WriteVoltageB(current_position_y);
          dac8562_delayUs(delay_us);

          if (current_position_x == end_x)
          {
            state = x_endToStart;
          }
          else if (current_position_x == start_x)
          {
            state = x_startToEnd;
          }
          else
          {
            result = false;
          }
          break;

        default:
          result = false;
          break;
      }
    }
  }

  return dac8562WriteVoltageAB(0) && result;
}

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
    uint16_t raw_code = 0U;
    bool converted = dac8562ConvertVoltage(millivolts, &raw_code);
    bool result = false;
    uint8_t command = 0U;

    if (converted && args->isStr(1U, "a"))
    {
      command = DAC8562_CMD_WRITE_A_UPDATE_A;
      result = dac8562WriteVoltageA(millivolts);
    }
    else if (converted && args->isStr(1U, "b"))
    {
      command = DAC8562_CMD_WRITE_B_UPDATE_B;
      result = dac8562WriteVoltageB(millivolts);
    }
    else if (converted && args->isStr(1U, "ab"))
    {
      result = dac8562WriteVoltageAB(millivolts);
    }

    if (result && command != 0U)
    {
      cliPrintf("DAC8562 set: OK, %ld mV -> raw=%u (0x%04X), MOSI=%02X %02X %02X\r\n",
                (long)millivolts, (unsigned int)raw_code,
                (unsigned int)raw_code, (unsigned int)command,
                (unsigned int)(raw_code >> 8),
                (unsigned int)(raw_code & 0xFFU));
    }
    else if (result)
    {
      cliPrintf("DAC8562 set: OK, %ld mV -> raw=%u (0x%04X), MOSI=18/19 %02X %02X\r\n",
                (long)millivolts, (unsigned int)raw_code,
                (unsigned int)raw_code, (unsigned int)(raw_code >> 8),
                (unsigned int)(raw_code & 0xFFU));
    }
    else
    {
      cliPrintf("DAC8562 set: FAIL\r\n");
    }
  }
  else if (args->argc == 3U && args->isStr(0U, "raw"))
  {
    int32_t raw_value = args->getData(2U);
    bool valid_channel = args->isStr(1U, "a") || args->isStr(1U, "b");
    uint8_t channel = args->isStr(1U, "b") ? 1U : 0U;
    bool result = valid_channel && raw_value >= 0 && raw_value <= UINT16_MAX &&
                  dac8562WriteRaw(channel, (uint16_t)raw_value);
    if (result)
    {
      uint16_t raw_code = (uint16_t)raw_value;
      uint8_t command = channel == 0U ? DAC8562_CMD_WRITE_A_UPDATE_A
                                      : DAC8562_CMD_WRITE_B_UPDATE_B;
      cliPrintf("DAC8562 raw: OK, raw=%u (0x%04X), MOSI=%02X %02X %02X\r\n",
                (unsigned int)raw_code, (unsigned int)raw_code,
                (unsigned int)command, (unsigned int)(raw_code >> 8),
                (unsigned int)(raw_code & 0xFFU));
    }
    else
    {
      cliPrintf("DAC8562 raw: FAIL\r\n");
    }
  }
  else if (args->argc == 2U && args->isStr(0U, "scan"))
  {
    int32_t delay_us = args->getData(1U);
    if (delay_us < 0)
    {
      cliPrintf("DAC8562 scan: invalid delay\r\n");
    }
    else
    {
      cliPrintf("DAC8562 raster triangle A=-5V..+5V, B=-5V..+5V; press any key to stop\r\n");
      cliPrintf("DAC8562 scan: %s\r\n",
                dac8562_scan((uint32_t)delay_us) ? "OK" : "FAIL");
    }
  }
  else
  {
    cliPrintf("dac8562 init|zero|get\r\n");
    cliPrintf("dac8562 set a|b|ab <millivolts>\r\n");
    cliPrintf("dac8562 raw a|b <0..65535>\r\n");
    cliPrintf("dac8562 scan <delay_us>\r\n");
  }
}
#endif

bool dac8562Init(void)
{
    bool result = spiIsBegin(_DEF_SPI1);

  gpioPinWrite(GPIO_DAC8562_SYNC, false);


  result = dac8562_writeReg(DAC8562_CMD_RESET, DAC8562_DATA_RESET_ALL) && result;
  result = dac8562_writeReg(DAC8562_CMD_POWER, DAC8562_DATA_POWER_AB) && result;
  result = dac8562_writeReg(DAC8562_CMD_REFERENCE, DAC8562_DATA_REFERENCE_ON) && result;
  result = dac8562_writeReg(DAC8562_CMD_GAIN, DAC8562_DATA_GAIN_B2_A2) && result;
  result = dac8562_writeReg(DAC8562_CMD_LDAC, DAC8562_DATA_LDAC_DISABLED) && result;
  delay(1);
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
  return dac8562_outputValue(channel == 0U ? DAC8562_CMD_WRITE_A_UPDATE_A
                                           : DAC8562_CMD_WRITE_B_UPDATE_B,
                             value);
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
