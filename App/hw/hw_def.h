#ifndef APP_HW_DEF_H_
#define APP_HW_DEF_H_

#include "def.h"
#include "main.h"

#define _USE_HW_ADC
#define HW_ADC_MAX_CH          1U
#define ADC_BUF_SIZE           100U
#define ADC_SAMPLE_RATE_HZ     50000U

#

#define _USE_HW_USB
#define HW_USB_MAX_CH         1U
#define HW_USB_CDC            1U
#define HW_USB_MSC            0U
#define HW_USB_HID            0U
#define HW_USB_CMP            0U
#define _USE_HW_CDC
#define _USE_HW_UART
#define HW_UART_MAX_CH         2U

#define _USE_HW_CLI
#define      HW_CLI_CMD_LIST_MAX    24
#define      HW_CLI_CMD_NAME_MAX    16
#define      HW_CLI_LINE_HIS_MAX    4
#define      HW_CLI_LINE_BUF_MAX    64

#define _USE_HW_GPIO
#define HW_GPIO_MAX_CH         3U
#define _USE_HW_LED
#define HW_LED_MAX_CH          1U
#define _USE_HW_BUTTON
#define HW_BUTTON_MAX_CH       1U

#define _USE_HW_SPI
#define HW_SPI_MAX_CH          1U
#define _USE_HW_DAC8562
#define _USE_HW_GALVANO_UART
#define _USE_HW_LINBO3
#define _USE_HW_FLASH

typedef enum
{
  GPIO_DAC8562_SYNC = 0,
  GPIO_LED,
  GPIO_BUTTON
} gpio_channel_t;

#define logPrintf printf

void delay(uint32_t ms);
uint32_t millis(void);

#endif
