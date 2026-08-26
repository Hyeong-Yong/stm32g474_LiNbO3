#ifndef APP_HW_H_
#define APP_HW_H_

#include "hw_def.h"
#include "qbuffer.h"
#include "crc.h"
#include "cli.h"
#include "gpio.h"
#include "led.h"
#include "button.h"
#include "cdc.h"
#include "usb/usb.h"
#include "uart.h"
#include "spi.h"
#include "adc.h"
#include "flash.h"
#include "dac8562.h"
#include "galvano_uart.h"
#include "LiNbO3.h"
#include "LiNbO3_uart.h"

void hwInit(void);

#endif
