#include "adc.h"
#include "cli.h"

extern ADC_HandleTypeDef hadc1;
extern TIM_HandleTypeDef htim6;

static volatile uint16_t adc_buffer[ADC_BUF_SIZE];
static volatile uint16_t adc_snapshot[ADC_BUF_SIZE];
static volatile uint32_t sequence_count;
static bool initialized;

static void getStatistics(uint16_t *average, uint16_t *minimum, uint16_t *maximum)
{
  uint32_t sum = 0U;
  uint16_t min_value = UINT16_MAX;
  uint16_t max_value = 0U;

  for (uint32_t i = 0U; i < ADC_BUF_SIZE; i++)
  {
    uint16_t value = adc_snapshot[i];
    sum += value;
    if (value < min_value) min_value = value;
    if (value > max_value) max_value = value;
  }
  *average = (uint16_t)(sum / ADC_BUF_SIZE);
  *minimum = min_value;
  *maximum = max_value;
}

#ifdef _USE_HW_CLI
static void printAdc(void)
{
  uint16_t average;
  uint16_t minimum;
  uint16_t maximum;
  getStatistics(&average, &minimum, &maximum);
  /* Keep the engineering-unit conversion on the Cortex-M4F so the hardware
     floating-point path is exercised by the normal ADC diagnostic. */
  uint32_t millivolts = (uint32_t)((((float)average * 3.3F) / 4095.0F) * 1000.0F + 0.5F);
  cliPrintf("ADC1 PA0 @ %lu SPS: avg=%u min=%u max=%u, %lu mV, dma=%lu\r\n",
            (unsigned long)ADC_SAMPLE_RATE_HZ,
            average, minimum, maximum, (unsigned long)millivolts,
            (unsigned long)sequence_count);
}

static void cliADC(cli_args_t *args)
{
  if (args->argc == 1U && args->isStr(0U, "show"))
  {
    printAdc();
  }
  else if (args->argc == 1U && args->isStr(0U, "raw"))
  {
    for (uint32_t i = 0U; i < ADC_BUF_SIZE; i++)
    {
      cliPrintf("%u%s", adc_snapshot[i], (i % 10U) == 9U ? "\r\n" : " ");
    }
  }
  else if (args->argc >= 1U && args->isStr(0U, "stream"))
  {
    uint32_t period = args->argc >= 2U ? (uint32_t)args->getData(1U) : 500U;
    if (period < 10U) period = 10U;
    cliPrintf("ADC stream; press any key to stop\r\n");
    while (cliKeepLoop())
    {
      printAdc();
      delay(period);
    }
  }
  else
  {
    cliPrintf("adc show|raw|stream [period_ms]\r\n");
  }
}
#endif

bool adcInit(void)
{
  if (HAL_ADCEx_Calibration_Start(&hadc1, ADC_SINGLE_ENDED) != HAL_OK)
  {
    return false;
  }
  if (HAL_ADC_Start_DMA(&hadc1, (uint32_t *)adc_buffer, ADC_BUF_SIZE) != HAL_OK)
  {
    return false;
  }
  /* Only complete buffers are consumed; avoid an unnecessary half-transfer IRQ. */
  __HAL_DMA_DISABLE_IT(hadc1.DMA_Handle, DMA_IT_HT);
  if (HAL_TIM_Base_Start(&htim6) != HAL_OK)
  {
    (void)HAL_ADC_Stop_DMA(&hadc1);
    return false;
  }
  initialized = true;
#ifdef _USE_HW_CLI
  (void)cliAdd("adc", cliADC);
#endif
  return true;
}

bool adcRestartCapture(void)
{
  if (!initialized)
  {
    return false;
  }

  if (HAL_TIM_Base_Stop(&htim6) != HAL_OK)
  {
    return false;
  }
  if (HAL_ADC_Stop_DMA(&hadc1) != HAL_OK)
  {
    return false;
  }

  __HAL_TIM_SET_COUNTER(&htim6, 0U);
  __HAL_TIM_CLEAR_FLAG(&htim6, TIM_FLAG_UPDATE);
  if (HAL_ADC_Start_DMA(&hadc1, (uint32_t *)adc_buffer, ADC_BUF_SIZE) != HAL_OK)
  {
    return false;
  }
  __HAL_DMA_DISABLE_IT(hadc1.DMA_Handle, DMA_IT_HT);
  if (HAL_TIM_Base_Start(&htim6) != HAL_OK)
  {
    (void)HAL_ADC_Stop_DMA(&hadc1);
    return false;
  }
  return true;
}

bool adcIsInit(void) { return initialized; }
const volatile uint16_t *adcGetBuffer(void) { return adc_snapshot; }
uint32_t adcGetBufferLength(void) { return ADC_BUF_SIZE; }
uint16_t adcGetAverageRaw(void) { uint16_t a, n, x; getStatistics(&a, &n, &x); return a; }
uint16_t adcGetMinRaw(void) { uint16_t a, n, x; getStatistics(&a, &n, &x); return n; }
uint16_t adcGetMaxRaw(void) { uint16_t a, n, x; getStatistics(&a, &n, &x); return x; }
float adcGetVoltage(void) { return ((float)adcGetAverageRaw() * 3.3F) / 4095.0F; }
uint32_t adcGetSequenceCount(void) { return sequence_count; }

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *handle)
{
  if (handle->Instance == ADC1)
  {
    /* At 10 kSPS the next DMA write is 100 us away, leaving enough time to
       publish a coherent 100-sample snapshot before the buffer wraps. */
    for (uint32_t i = 0U; i < ADC_BUF_SIZE; i++)
    {
      adc_snapshot[i] = adc_buffer[i];
    }
    sequence_count++;
  }
}
