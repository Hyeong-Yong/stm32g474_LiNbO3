#include "LiNbO3.h"
#include "LiNbO3_uart.h"
#include "adc.h"
#include "crc.h"
#include "dac8562.h"
#include <math.h>

#define LINBO3_STX                    0x02U
#define LINBO3_ETX                    0x03U
#define LINBO3_RX_DATA_MAX            32U
#define LINBO3_TX_FRAME_MAX           (ADC_BUF_SIZE * 2U + 32U)
#define LINBO3_RX_TIMEOUT_MS          100U
#define LINBO3_WAVEFORM_MIN_MILLIHZ   1000U
#define LINBO3_WAVEFORM_MAX_MILLIHZ   (LINBO3_WAVEFORM_MAX_HZ * 1000U)
#define LINBO3_TWO_PI                 6.28318530717958647692F
#define LINBO3_SWEEP_MAX_CYCLES       100U

#define LINBO3_SWEEP_STATE_IDLE       0U
#define LINBO3_SWEEP_STATE_CAPTURING  1U
#define LINBO3_SWEEP_STATE_COMPLETE   2U
#define LINBO3_SWEEP_STATE_CANCELLED  3U
#define LINBO3_SWEEP_STATE_ERROR      4U

typedef enum
{
  RX_WAIT_STX = 0,
  RX_LENGTH_L,
  RX_LENGTH_H,
  RX_INSTRUCTION,
  RX_DATA,
  RX_CRC_L,
  RX_CRC_H,
  RX_ETX
} rx_state_t;

typedef struct
{
  rx_state_t state;
  uint16_t length;
  uint16_t data_length;
  uint16_t data_position;
  uint16_t received_crc;
  uint8_t instruction;
  uint8_t data[LINBO3_RX_DATA_MAX];
  uint8_t crc_data[LINBO3_RX_DATA_MAX + 4U];
  uint16_t crc_data_length;
  uint32_t last_byte_ms;
} rx_parser_t;

static rx_parser_t rx_parser;
static uint8_t tx_frame[LINBO3_TX_FRAME_MAX];
static uint16_t adc_samples[ADC_BUF_SIZE];
static uint8_t adc_payload[24U + ADC_BUF_SIZE * 2U];
static uint16_t waveform_codes[LINBO3_WAVEFORM_POINTS];
static bool initialized;
static bool connected_previous;
static bool streaming;
static bool acquire_once;
static uint32_t last_adc_sequence;
static uint64_t next_sample_index;
static uint32_t dropped_blocks;
static volatile bool waveform_running;
static volatile uint8_t waveform_index;
static uint8_t waveform_channel;
static uint32_t waveform_frequency_millihz;
static int32_t waveform_amplitude_mv;
static int32_t waveform_offset_mv;
static bool sweep_capture_active;
static uint16_t sweep_capture_cycles;
static uint32_t sweep_target_samples;
static uint32_t sweep_captured_samples;

static void writeU16(uint8_t *data, uint16_t value)
{
  data[0] = (uint8_t)value;
  data[1] = (uint8_t)(value >> 8);
}

static void writeU32(uint8_t *data, uint32_t value)
{
  data[0] = (uint8_t)value;
  data[1] = (uint8_t)(value >> 8);
  data[2] = (uint8_t)(value >> 16);
  data[3] = (uint8_t)(value >> 24);
}

static void writeU64(uint8_t *data, uint64_t value)
{
  for (uint32_t i = 0U; i < 8U; i++)
  {
    data[i] = (uint8_t)(value >> (i * 8U));
  }
}

static uint16_t readU16(const uint8_t *data)
{
  return (uint16_t)data[0] | ((uint16_t)data[1] << 8);
}

static int32_t readS32(const uint8_t *data)
{
  uint32_t value = (uint32_t)data[0] |
                   ((uint32_t)data[1] << 8) |
                   ((uint32_t)data[2] << 16) |
                   ((uint32_t)data[3] << 24);
  return (int32_t)value;
}

static uint32_t readU32(const uint8_t *data)
{
  return (uint32_t)data[0] |
         ((uint32_t)data[1] << 8) |
         ((uint32_t)data[2] << 16) |
         ((uint32_t)data[3] << 24);
}

static void parserReset(void)
{
  memset(&rx_parser, 0, sizeof(rx_parser));
  rx_parser.state = RX_WAIT_STX;
  rx_parser.last_byte_ms = millis();
}

static bool sendPacket(uint8_t instruction, const uint8_t *data, uint16_t data_length)
{
  uint16_t length = (uint16_t)(data_length + 3U);
  uint32_t total_length = (uint32_t)data_length + 7U;

  if (!LiNbO3UartIsConnected() || total_length > sizeof(tx_frame))
  {
    return false;
  }

  tx_frame[0] = LINBO3_STX;
  writeU16(&tx_frame[1], length);
  tx_frame[3] = instruction;
  if (data_length > 0U && data != NULL)
  {
    memcpy(&tx_frame[4], data, data_length);
  }

  uint16_t crc = crc16_compute(tx_frame, (size_t)data_length + 4U);
  writeU16(&tx_frame[4U + data_length], crc);
  tx_frame[6U + data_length] = LINBO3_ETX;

  return LiNbO3UartWrite(tx_frame, total_length) == total_length;
}

static void sendAck(uint8_t request_instruction, uint8_t status)
{
  uint8_t payload[2] = {request_instruction, status};
  (void)sendPacket(status == 0U ? LINBO3_INST_ACK : LINBO3_INST_ERROR,
                   payload, sizeof(payload));
}

static void sendDacStatus(uint8_t status)
{
  uint8_t payload[9];
  payload[0] = status;
  writeU32(&payload[1], (uint32_t)dac8562GetVoltageA());
  writeU32(&payload[5], (uint32_t)dac8562GetVoltageB());
  (void)sendPacket(LINBO3_INST_DAC_STATUS, payload, sizeof(payload));
}

static void sendDeviceInfo(void)
{
  uint8_t payload[40] = {0U};
  const char name[] = "STM32G474-LNO3";

  payload[0] = LINBO3_PROTOCOL_VERSION;
  payload[1] = 1U;
  payload[2] = 1U;
  payload[3] = 0U;
  writeU32(&payload[4], ADC_SAMPLE_RATE_HZ);
  writeU16(&payload[8], ADC_BUF_SIZE);
  payload[10] = 12U;
  payload[11] = 1U;
  writeU32(&payload[12], (uint32_t)-10000);
  writeU32(&payload[16], 10000U);
  memcpy(&payload[20], name, sizeof(name) - 1U);
  writeU16(&payload[36], LINBO3_WAVEFORM_POINTS);
  writeU16(&payload[38], LINBO3_WAVEFORM_MAX_HZ);
  (void)sendPacket(LINBO3_INST_DEVICE_INFO_REPLY, payload, sizeof(payload));
}

static void waveformTimerStop(void)
{
  __HAL_RCC_TIM7_CLK_ENABLE();
  TIM7->CR1 = 0U;
  TIM7->DIER = 0U;
  TIM7->SR = 0U;
  HAL_NVIC_DisableIRQ(TIM7_DAC_IRQn);
  HAL_NVIC_ClearPendingIRQ(TIM7_DAC_IRQn);
  waveform_running = false;
}

static bool waveformTimerStart(uint32_t frequency_millihz)
{
  uint64_t update_rate_millihz = (uint64_t)frequency_millihz * LINBO3_WAVEFORM_POINTS;
  uint64_t timer_clock_hz = HAL_RCC_GetPCLK1Freq();
  if ((RCC->CFGR & RCC_CFGR_PPRE1) != RCC_HCLK_DIV1)
  {
    timer_clock_hz *= 2ULL;
  }
  uint64_t total_counts = (timer_clock_hz * 1000ULL + update_rate_millihz / 2ULL) /
                          update_rate_millihz;
  uint64_t divider = (total_counts + 65535ULL) / 65536ULL;

  if (total_counts == 0ULL || divider == 0ULL || divider > 65536ULL)
  {
    return false;
  }
  uint64_t period = (total_counts + divider / 2ULL) / divider;
  if (period == 0ULL || period > 65536ULL)
  {
    return false;
  }

  waveformTimerStop();
  __HAL_RCC_TIM7_CLK_ENABLE();
  TIM7->PSC = (uint32_t)(divider - 1ULL);
  TIM7->ARR = (uint32_t)(period - 1ULL);
  TIM7->CNT = 0U;
  TIM7->EGR = TIM_EGR_UG;
  TIM7->SR = 0U;
  TIM7->DIER = TIM_DIER_UIE;
  HAL_NVIC_SetPriority(TIM7_DAC_IRQn, 2U, 0U);
  HAL_NVIC_ClearPendingIRQ(TIM7_DAC_IRQn);
  HAL_NVIC_EnableIRQ(TIM7_DAC_IRQn);
  /* waveform_codes[0] is written before the timer starts. Begin the IRQ
     sequence at point 1 so the first point is not output twice. */
  waveform_index = 1U;
  waveform_running = true;
  TIM7->CR1 = TIM_CR1_ARPE | TIM_CR1_CEN;
  return true;
}

static void sendWaveformStatus(uint8_t status)
{
  uint8_t payload[16];
  payload[0] = status;
  payload[1] = waveform_running ? 1U : 0U;
  payload[2] = waveform_channel;
  payload[3] = LINBO3_WAVEFORM_POINTS;
  writeU32(&payload[4], waveform_frequency_millihz);
  writeU32(&payload[8], (uint32_t)waveform_amplitude_mv);
  writeU32(&payload[12], (uint32_t)waveform_offset_mv);
  (void)sendPacket(LINBO3_INST_WAVEFORM_STATUS, payload, sizeof(payload));
}

static bool sendSweepStatus(uint8_t status, uint8_t state)
{
  uint8_t payload[24];
  payload[0] = status;
  payload[1] = state;
  payload[2] = waveform_channel;
  payload[3] = (uint8_t)sweep_capture_cycles;
  writeU32(&payload[4], waveform_frequency_millihz);
  writeU32(&payload[8], (uint32_t)waveform_amplitude_mv);
  writeU32(&payload[12], sweep_target_samples);
  writeU32(&payload[16], sweep_captured_samples);
  writeU32(&payload[20], dropped_blocks);
  return sendPacket(LINBO3_INST_SWEEP_STATUS, payload, sizeof(payload));
}

static bool waveformStart(uint8_t channel, uint32_t frequency_millihz,
                          int32_t amplitude_mv, int32_t offset_mv)
{
  if (channel > 1U || frequency_millihz < LINBO3_WAVEFORM_MIN_MILLIHZ ||
      frequency_millihz > LINBO3_WAVEFORM_MAX_MILLIHZ || amplitude_mv < 0 ||
      amplitude_mv > 10000 || offset_mv < -10000 || offset_mv > 10000 ||
      offset_mv - amplitude_mv < -10000 ||
      offset_mv + amplitude_mv > 10000)
  {
    return false;
  }

  waveformTimerStop();
  for (uint32_t i = 0U; i < LINBO3_WAVEFORM_POINTS; i++)
  {
    float phase = LINBO3_TWO_PI * (float)i / (float)LINBO3_WAVEFORM_POINTS;
    int32_t millivolts = offset_mv + (int32_t)lroundf((float)amplitude_mv * sinf(phase));
    if (!dac8562ConvertVoltage(millivolts, &waveform_codes[i]))
    {
      return false;
    }
  }

  waveform_channel = channel;
  waveform_frequency_millihz = frequency_millihz;
  waveform_amplitude_mv = amplitude_mv;
  waveform_offset_mv = offset_mv;
  (void)dac8562WriteRaw(channel, waveform_codes[0]);
  return waveformTimerStart(frequency_millihz);
}

static void waveformStop(bool apply_offset)
{
  waveformTimerStop();
  if (apply_offset)
  {
    if (waveform_channel == 0U)
      (void)dac8562WriteVoltageA(waveform_offset_mv);
    else
      (void)dac8562WriteVoltageB(waveform_offset_mv);
  }
}

static void sweepCaptureFinish(uint8_t state, uint8_t status, bool send_status)
{
  sweep_capture_active = false;
  waveformStop(true);
  if (send_status)
  {
    (void)sendSweepStatus(status, state);
  }
}

static void sweepCaptureCancel(bool send_status)
{
  if (sweep_capture_active)
  {
    sweepCaptureFinish(LINBO3_SWEEP_STATE_CANCELLED, 0U, send_status);
  }
  else if (send_status)
  {
    (void)sendSweepStatus(0U, LINBO3_SWEEP_STATE_IDLE);
  }
}

static bool sweepCaptureStart(uint8_t channel, uint32_t frequency_millihz,
                              int32_t amplitude_mv, uint16_t cycles)
{
  /* Stop the previous channel before replacing its configuration fields. */
  sweepCaptureCancel(false);
  if (channel > 1U || frequency_millihz < LINBO3_WAVEFORM_MIN_MILLIHZ ||
      frequency_millihz > LINBO3_WAVEFORM_MAX_MILLIHZ || amplitude_mv < 0 ||
      amplitude_mv > 10000 || cycles == 0U || cycles > LINBO3_SWEEP_MAX_CYCLES)
  {
    waveform_channel = channel;
    waveform_frequency_millihz = frequency_millihz;
    waveform_amplitude_mv = amplitude_mv;
    waveform_offset_mv = 0;
    sweep_capture_cycles = cycles;
    sweep_target_samples = 0U;
    sweep_captured_samples = 0U;
    return false;
  }

  uint64_t numerator = (uint64_t)ADC_SAMPLE_RATE_HZ * cycles * 1000ULL;
  uint64_t target_samples = (numerator + frequency_millihz - 1ULL) /
                            frequency_millihz;
  if (target_samples == 0ULL || target_samples > UINT32_MAX)
  {
    return false;
  }

  waveform_channel = channel;
  waveform_frequency_millihz = frequency_millihz;
  waveform_amplitude_mv = amplitude_mv;
  waveform_offset_mv = 0;
  sweep_capture_cycles = cycles;
  sweep_target_samples = (uint32_t)target_samples;
  sweep_captured_samples = 0U;
  streaming = false;
  acquire_once = false;
  dropped_blocks = 0U;
  next_sample_index = 0U;

  if (!waveformStart(channel, frequency_millihz, amplitude_mv, 0))
  {
    return false;
  }
  if (!adcRestartCapture())
  {
    waveformStop(true);
    return false;
  }

  last_adc_sequence = adcGetSequenceCount();
  sweep_capture_active = true;
  if (!sendSweepStatus(0U, LINBO3_SWEEP_STATE_CAPTURING))
  {
    sweepCaptureFinish(LINBO3_SWEEP_STATE_ERROR, 6U, false);
    return false;
  }
  return true;
}

static bool copyLatestAdc(uint16_t *destination, uint32_t *sequence)
{
  const volatile uint16_t *source = adcGetBuffer();
  uint32_t before;
  uint32_t after;

  for (uint32_t attempt = 0U; attempt < 3U; attempt++)
  {
    before = adcGetSequenceCount();
    if (before == 0U)
    {
      return false;
    }
    for (uint32_t i = 0U; i < ADC_BUF_SIZE; i++)
    {
      destination[i] = source[i];
    }
    after = adcGetSequenceCount();
    if (before == after)
    {
      *sequence = after;
      return true;
    }
  }
  return false;
}

static bool sendAdcBlock(uint16_t sample_count)
{
  uint32_t sequence;

  if (sample_count == 0U || sample_count > ADC_BUF_SIZE)
  {
    return false;
  }
  if (!copyLatestAdc(adc_samples, &sequence))
  {
    return false;
  }

  if (last_adc_sequence != 0U && sequence > last_adc_sequence + 1U)
  {
    dropped_blocks += sequence - last_adc_sequence - 1U;
    next_sample_index += (uint64_t)(sequence - last_adc_sequence - 1U) * ADC_BUF_SIZE;
  }

  writeU32(&adc_payload[0], sequence);
  writeU64(&adc_payload[4], next_sample_index);
  writeU32(&adc_payload[12], ADC_SAMPLE_RATE_HZ);
  writeU16(&adc_payload[16], sample_count);
  adc_payload[18] = 12U;
  adc_payload[19] = 0U;
  writeU32(&adc_payload[20], dropped_blocks);
  for (uint32_t i = 0U; i < sample_count; i++)
  {
    writeU16(&adc_payload[24U + i * 2U], adc_samples[i]);
  }

  last_adc_sequence = sequence;
  next_sample_index += sample_count;
  uint16_t payload_length = (uint16_t)(24U + sample_count * 2U);
  if (!sendPacket(LINBO3_INST_ADC_DATA, adc_payload, payload_length))
  {
    dropped_blocks++;
    return false;
  }
  return true;
}

static void processCommand(uint8_t instruction, const uint8_t *data, uint16_t data_length)
{
  switch (instruction)
  {
    case LINBO3_INST_ADC_ACQUIRE:
      if (sweep_capture_active) sweepCaptureCancel(true);
      acquire_once = true;
      last_adc_sequence = adcGetSequenceCount();
      next_sample_index = 0U;
      dropped_blocks = 0U;
      sendAck(instruction, 0U);
      break;

    case LINBO3_INST_STREAM_START:
      if (sweep_capture_active) sweepCaptureCancel(true);
      streaming = true;
      acquire_once = false;
      last_adc_sequence = adcGetSequenceCount();
      next_sample_index = 0U;
      dropped_blocks = 0U;
      sendAck(instruction, 0U);
      break;

    case LINBO3_INST_STREAM_STOP:
      if (sweep_capture_active) sweepCaptureCancel(true);
      streaming = false;
      acquire_once = false;
      sendAck(instruction, 0U);
      break;

    case LINBO3_INST_DAC_SET:
      if (data_length == 5U)
      {
        if (sweep_capture_active) sweepCaptureCancel(true);
        waveformStop(false);
        int32_t millivolts = readS32(&data[1]);
        bool result = false;
        if (data[0] == 0U) result = dac8562WriteVoltageA(millivolts);
        else if (data[0] == 1U) result = dac8562WriteVoltageB(millivolts);
        else if (data[0] == 2U) result = dac8562WriteVoltageAB(millivolts);
        sendDacStatus(result ? 0U : 2U);
      }
      else
      {
        sendAck(instruction, 1U);
      }
      break;

    case LINBO3_INST_WAVEFORM_START:
      if (data_length == 13U)
      {
        if (sweep_capture_active) sweepCaptureCancel(true);
        bool result = waveformStart(data[0], readU32(&data[1]),
                                    readS32(&data[5]), readS32(&data[9]));
        sendWaveformStatus(result ? 0U : 4U);
      }
      else
      {
        sendAck(instruction, 1U);
      }
      break;

    case LINBO3_INST_WAVEFORM_STOP:
      if (sweep_capture_active) sweepCaptureCancel(true);
      waveformStop(true);
      sendWaveformStatus(0U);
      break;

    case LINBO3_INST_SWEEP_CAPTURE_START:
      if (data_length == 11U)
      {
        bool result = sweepCaptureStart(data[0], readU32(&data[1]),
                                        readS32(&data[5]), readU16(&data[9]));
        if (!result)
        {
          sweep_capture_active = false;
          waveformStop(true);
          (void)sendSweepStatus(4U, LINBO3_SWEEP_STATE_ERROR);
        }
      }
      else
      {
        sendAck(instruction, 1U);
      }
      break;

    case LINBO3_INST_SWEEP_CAPTURE_STOP:
      sweepCaptureCancel(true);
      break;

    case LINBO3_INST_DAC_GET:
      sendDacStatus(0U);
      break;

    case LINBO3_INST_DEVICE_INFO:
      sendDeviceInfo();
      break;

    default:
      sendAck(instruction, 3U);
      break;
  }
}

static void parserPush(uint8_t value)
{
  uint32_t now = millis();
  if (rx_parser.state != RX_WAIT_STX &&
      (now - rx_parser.last_byte_ms) > LINBO3_RX_TIMEOUT_MS)
  {
    parserReset();
  }
  rx_parser.last_byte_ms = now;

  switch (rx_parser.state)
  {
    case RX_WAIT_STX:
      if (value == LINBO3_STX)
      {
        parserReset();
        rx_parser.crc_data[0] = value;
        rx_parser.crc_data_length = 1U;
        rx_parser.state = RX_LENGTH_L;
      }
      break;

    case RX_LENGTH_L:
      rx_parser.length = value;
      rx_parser.crc_data[rx_parser.crc_data_length++] = value;
      rx_parser.state = RX_LENGTH_H;
      break;

    case RX_LENGTH_H:
      rx_parser.length |= (uint16_t)value << 8;
      rx_parser.crc_data[rx_parser.crc_data_length++] = value;
      if (rx_parser.length < 3U || rx_parser.length > LINBO3_RX_DATA_MAX + 3U)
      {
        parserReset();
      }
      else
      {
        rx_parser.data_length = rx_parser.length - 3U;
        rx_parser.state = RX_INSTRUCTION;
      }
      break;

    case RX_INSTRUCTION:
      rx_parser.instruction = value;
      rx_parser.crc_data[rx_parser.crc_data_length++] = value;
      rx_parser.state = rx_parser.data_length > 0U ? RX_DATA : RX_CRC_L;
      break;

    case RX_DATA:
      rx_parser.data[rx_parser.data_position++] = value;
      rx_parser.crc_data[rx_parser.crc_data_length++] = value;
      if (rx_parser.data_position >= rx_parser.data_length)
      {
        rx_parser.state = RX_CRC_L;
      }
      break;

    case RX_CRC_L:
      rx_parser.received_crc = value;
      rx_parser.state = RX_CRC_H;
      break;

    case RX_CRC_H:
      rx_parser.received_crc |= (uint16_t)value << 8;
      rx_parser.state = RX_ETX;
      break;

    case RX_ETX:
      if (value == LINBO3_ETX &&
          crc16_compute(rx_parser.crc_data, rx_parser.crc_data_length) ==
              rx_parser.received_crc)
      {
        processCommand(rx_parser.instruction, rx_parser.data, rx_parser.data_length);
      }
      parserReset();
      break;

    default:
      parserReset();
      break;
  }
}

bool LiNbO3Init(void)
{
  waveformTimerStop();
  parserReset();
  initialized = LiNbO3UartInit();
  connected_previous = false;
  streaming = false;
  acquire_once = false;
  sweep_capture_active = false;
  sweep_capture_cycles = 0U;
  sweep_target_samples = 0U;
  sweep_captured_samples = 0U;
  last_adc_sequence = 0U;
  next_sample_index = 0U;
  dropped_blocks = 0U;
  return initialized;
}

void LiNbO3Update(void)
{
  if (!initialized)
  {
    return;
  }

  bool connected = LiNbO3UartIsConnected();
  if (!connected)
  {
    if (connected_previous)
    {
      streaming = false;
      acquire_once = false;
      sweep_capture_active = false;
      waveformStop(false);
      (void)dac8562WriteVoltageAB(0);
      parserReset();
    }
    connected_previous = false;
    return;
  }

  if (!connected_previous)
  {
    /* Announce readiness when the host asserts DTR. This also recovers when
       the PC's first DEVICE_INFO request arrives during CDC port startup. */
    parserReset();
    sendDeviceInfo();
    sendDacStatus(0U);
  }
  connected_previous = true;

  uint32_t available = LiNbO3UartAvailable();
  while (available-- > 0U)
  {
    parserPush(LiNbO3UartRead());
  }

  uint32_t current_sequence = adcGetSequenceCount();
  if (sweep_capture_active && current_sequence != 0U &&
      current_sequence != last_adc_sequence)
  {
    if (last_adc_sequence != 0U && current_sequence != last_adc_sequence + 1U)
    {
      if (current_sequence > last_adc_sequence)
      {
        dropped_blocks += current_sequence - last_adc_sequence - 1U;
      }
      sweepCaptureFinish(LINBO3_SWEEP_STATE_ERROR, 5U, true);
      return;
    }

    uint32_t remaining = sweep_target_samples - sweep_captured_samples;
    uint16_t sample_count = (uint16_t)(remaining < ADC_BUF_SIZE ? remaining : ADC_BUF_SIZE);
    if (!sendAdcBlock(sample_count))
    {
      sweepCaptureFinish(LINBO3_SWEEP_STATE_ERROR, 6U, true);
      return;
    }
    sweep_captured_samples += sample_count;
    if (sweep_captured_samples >= sweep_target_samples)
    {
      sweepCaptureFinish(LINBO3_SWEEP_STATE_COMPLETE, 0U, true);
    }
  }
  else if ((streaming || acquire_once) && current_sequence != 0U &&
      current_sequence != last_adc_sequence)
  {
    (void)sendAdcBlock(ADC_BUF_SIZE);
    acquire_once = false;
  }
}

bool LiNbO3IsStreaming(void)
{
  return streaming;
}

uint32_t LiNbO3GetDroppedBlockCount(void)
{
  return dropped_blocks;
}

void LiNbO3TimerIRQHandler(void)
{
  if ((TIM7->SR & TIM_SR_UIF) != 0U && (TIM7->DIER & TIM_DIER_UIE) != 0U)
  {
    TIM7->SR &= ~TIM_SR_UIF;
    if (waveform_running)
    {
      (void)dac8562WriteRaw(waveform_channel, waveform_codes[waveform_index]);
      waveform_index = (uint8_t)((waveform_index + 1U) % LINBO3_WAVEFORM_POINTS);
    }
  }
}
