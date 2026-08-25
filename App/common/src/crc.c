#include "crc.h"

uint16_t crc16_compute(const uint8_t *data, size_t length)
{
  uint16_t crc = 0U;

  if (data == NULL)
  {
    return 0U;
  }

  for (size_t i = 0U; i < length; i++)
  {
    crc ^= (uint16_t)data[i] << 8;
    for (uint32_t bit = 0U; bit < 8U; bit++)
    {
      crc = (crc & 0x8000U) != 0U ? (uint16_t)((crc << 1) ^ 0x8005U)
                                  : (uint16_t)(crc << 1);
    }
  }
  return crc;
}
