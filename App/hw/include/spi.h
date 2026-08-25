#ifndef APP_HW_SPI_H_
#define APP_HW_SPI_H_

#include "hw_def.h"

#define SPI_MODE0 0U
#define SPI_MODE1 1U
#define SPI_MODE2 2U
#define SPI_MODE3 3U

bool spiInit(void);
bool spiBegin(uint8_t channel);
bool spiIsBegin(uint8_t channel);
bool spiTransfer(uint8_t channel, const uint8_t *tx_data, uint8_t *rx_data,
                 uint32_t length, uint32_t timeout);
uint8_t spiTransfer8(uint8_t channel, uint8_t data);
uint16_t spiTransfer16(uint8_t channel, uint16_t data);

#endif
