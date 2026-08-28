#include "spi.h"

extern SPI_HandleTypeDef hspi1;

typedef struct
{
  bool open;
  SPI_HandleTypeDef *handle;
} spi_entry_t;

static spi_entry_t spi_table[HW_SPI_MAX_CH];

bool spiInit(void)
{
  memset(spi_table, 0, sizeof(spi_table));
  return true;
}

bool spiBegin(uint8_t channel)
{
  if (channel != _DEF_SPI1)
  {
    return false;
  }
  spi_table[channel].handle = &hspi1;
  spi_table[channel].open = true;
  return true;
}

bool spiIsBegin(uint8_t channel)
{
  return channel < HW_SPI_MAX_CH && spi_table[channel].open;
}

bool spiTransfer(uint8_t channel, const uint8_t *tx_data, uint8_t *rx_data,
                 uint32_t length, uint32_t timeout)
{
  if (!spiIsBegin(channel) || tx_data == NULL || rx_data == NULL ||
      length == 0U || length > UINT16_MAX)
  {
    return false;
  }

  HAL_StatusTypeDef status = HAL_SPI_TransmitReceive(spi_table[channel].handle,
                                                      (uint8_t *)tx_data,
                                                      rx_data,
                                                      (uint16_t)length,
                                                      timeout);
  return status == HAL_OK;
}

uint8_t spiTransfer8(uint8_t channel, uint8_t data)
{
  uint8_t rx = 0U;
  (void)spiTransfer(channel, &data, &rx, 1U, 10U);
  return rx;
}

uint16_t spiTransfer16(uint8_t channel, uint16_t data)
{
  uint8_t tx[2] = {(uint8_t)(data >> 8), (uint8_t)data};
  uint8_t rx[2] = {0U, 0U};
  (void)spiTransfer(channel, tx, rx, 2U, 10U);
  return (uint16_t)(((uint16_t)rx[0] << 8) | rx[1]);
}
