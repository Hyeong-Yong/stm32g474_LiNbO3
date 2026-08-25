#include "flash.h"
#include "cli.h"

#define INTERNAL_FLASH_START 0x08000000UL

static bool rangeIsValid(uint32_t address, uint32_t length)
{
  uint32_t flash_end = INTERNAL_FLASH_START + FLASH_SIZE;
  return length > 0U && address >= INTERNAL_FLASH_START &&
         address < flash_end && length <= (flash_end - address);
}

static bool isDualBank(void)
{
#if defined(FLASH_OPTR_DBANK)
  return (FLASH->OPTR & FLASH_OPTR_DBANK) != 0U;
#else
  return false;
#endif
}

static uint32_t pageSize(void)
{
#if defined(FLASH_PAGE_SIZE_128_BITS)
  return isDualBank() ? FLASH_PAGE_SIZE : FLASH_PAGE_SIZE_128_BITS;
#else
  return FLASH_PAGE_SIZE;
#endif
}

static uint32_t bankForAddress(uint32_t address)
{
#if defined(FLASH_OPTR_DBANK)
  if (isDualBank() &&
      address >= (INTERNAL_FLASH_START + FLASH_BANK_SIZE))
  {
    return FLASH_BANK_2;
  }
#endif
  return FLASH_BANK_1;
}

static uint32_t pageForAddress(uint32_t address, uint32_t bank)
{
  uint32_t bank_start = INTERNAL_FLASH_START;
#if defined(FLASH_OPTR_DBANK)
  if (bank == FLASH_BANK_2) bank_start += FLASH_BANK_SIZE;
#else
  (void)bank;
#endif
  return (address - bank_start) / pageSize();
}

#ifdef _USE_HW_CLI
static void cliFlash(cli_args_t *args)
{
  if (args->argc == 1U && args->isStr(0U, "info"))
  {
    cliPrintf("flash start=0x%08lX size=%lu page=%u\r\n",
              (unsigned long)flashGetStartAddress(),
              (unsigned long)flashGetSize(), (unsigned int)pageSize());
  }
  else if (args->argc == 3U && args->isStr(0U, "read"))
  {
    uint32_t address = (uint32_t)args->getData(1U);
    uint32_t length = (uint32_t)args->getData(2U);
    if (length > 64U) length = 64U;
    uint8_t value;
    for (uint32_t i = 0U; i < length; i++)
    {
      if (!flashRead(address + i, &value, 1U)) break;
      cliPrintf("%02X%s", value, (i % 16U) == 15U ? "\r\n" : " ");
    }
    cliPrintf("\r\n");
  }
  else
  {
    cliPrintf("flash info|read <address> <length(max 64)>\r\n");
    cliPrintf("erase/write are API-only to protect the running firmware\r\n");
  }
}
#endif

bool flashInit(void)
{
#ifdef _USE_HW_CLI
  (void)cliAdd("flash", cliFlash);
#endif
  return true;
}

uint32_t flashGetStartAddress(void) { return INTERNAL_FLASH_START; }
uint32_t flashGetSize(void) { return FLASH_SIZE; }

bool flashRead(uint32_t address, uint8_t *data, uint32_t length)
{
  if (data == NULL || !rangeIsValid(address, length)) return false;
  memcpy(data, (const void *)address, length);
  return true;
}

bool flashErase(uint32_t address, uint32_t length)
{
  if (!rangeIsValid(address, length)) return false;
  uint32_t erase_page_size = pageSize();
  uint32_t first = address & ~(erase_page_size - 1U);
  uint32_t last = (address + length - 1U) & ~(erase_page_size - 1U);
  uint32_t bank = bankForAddress(first);
  if (bankForAddress(last) != bank) return false;

  FLASH_EraseInitTypeDef erase = {0};
  uint32_t error = 0U;
  erase.TypeErase = FLASH_TYPEERASE_PAGES;
  erase.Banks = bank;
  erase.Page = pageForAddress(first, bank);
  erase.NbPages = ((last - first) / erase_page_size) + 1U;

  if (HAL_FLASH_Unlock() != HAL_OK) return false;
  HAL_StatusTypeDef status = HAL_FLASHEx_Erase(&erase, &error);
  (void)HAL_FLASH_Lock();
  return status == HAL_OK;
}

bool flashWrite(uint32_t address, const uint8_t *data, uint32_t length)
{
  if (data == NULL || !rangeIsValid(address, length)) return false;
  uint32_t aligned_start = address & ~7UL;
  uint32_t end = address + length;
  bool result = HAL_FLASH_Unlock() == HAL_OK;

  for (uint32_t write_address = aligned_start; result && write_address < end; write_address += 8U)
  {
    uint64_t current = *(const uint64_t *)write_address;
    uint64_t merged = current;
    uint8_t *bytes = (uint8_t *)&merged;
    for (uint32_t i = 0U; i < 8U; i++)
    {
      uint32_t byte_address = write_address + i;
      if (byte_address >= address && byte_address < end)
      {
        bytes[i] = data[byte_address - address];
      }
    }
    if ((merged | current) != current)
    {
      result = false; /* Flash cannot change a programmed 0 bit back to 1. */
    }
    else if (merged != current &&
             HAL_FLASH_Program(FLASH_TYPEPROGRAM_DOUBLEWORD, write_address, merged) != HAL_OK)
    {
      result = false;
    }
  }
  (void)HAL_FLASH_Lock();
  return result;
}
