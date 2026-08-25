#include "usb.h"
#include "cdc.h"
#include "cli.h"

#ifdef _USE_HW_USB

static bool is_init = false;
static UsbMode_t is_usb_mode = USB_NON_MODE;
static USBD_DescriptorsTypeDef *p_desc = NULL;

USBD_HandleTypeDef USBD_Device;

extern PCD_HandleTypeDef hpcd_USB_FS;
extern USBD_CDC_ItfTypeDef USBD_CDC_fops;
extern USBD_DescriptorsTypeDef CDC_Desc;
extern volatile uint32_t usb_diag_reset_count;
extern volatile uint32_t usb_diag_setup_count;
extern volatile uint32_t usb_diag_data_in_count;
extern volatile uint32_t usb_diag_data_out_count;
extern volatile uint8_t usb_diag_last_setup[8];

#ifdef _USE_HW_CLI
static void cliUSB(cli_args_t *args);
#endif

bool usbInit(void)
{
  RCC_CRSInitTypeDef crs_init = {0};

  /* STM32G474 USB FS uses HSI48 synchronized from USB SOF through CRS. */
  __HAL_RCC_CRS_CLK_ENABLE();
  crs_init.Prescaler = RCC_CRS_SYNC_DIV1;
  crs_init.Source = RCC_CRS_SYNC_SOURCE_USB;
  crs_init.Polarity = RCC_CRS_SYNC_POLARITY_RISING;
  crs_init.ReloadValue = RCC_CRS_RELOADVALUE_DEFAULT;
  crs_init.ErrorLimitValue = RCC_CRS_ERRORLIMIT_DEFAULT;
  crs_init.HSI48CalibrationValue = RCC_CRS_HSI48CALIBRATION_DEFAULT;
  HAL_RCCEx_CRSConfig(&crs_init);

#ifdef _USE_HW_CLI
  (void)cliAdd("usb", cliUSB);
#endif

  return true;
}

bool usbBegin(UsbMode_t usb_mode)
{
  if (is_init)
  {
    usbDeInit();
  }

  if (usb_mode != USB_CDC_MODE)
  {
    logPrintf("[NG] usbBegin(): unsupported mode %d\r\n", usb_mode);
    return false;
  }

#if HW_USB_CDC == 1
  if (USBD_Init(&USBD_Device, &CDC_Desc, DEVICE_FS) != USBD_OK)
  {
    is_usb_mode = USB_NON_MODE;
    p_desc = NULL;
    logPrintf("[NG] usbBegin(): USB core initialization failed\r\n");
    return false;
  }

  if (USBD_RegisterClass(&USBD_Device, USBD_CDC_CLASS) != USBD_OK ||
      USBD_CDC_RegisterInterface(&USBD_Device, &USBD_CDC_fops) != USBD_OK ||
      USBD_Start(&USBD_Device) != USBD_OK)
  {
    (void)USBD_DeInit(&USBD_Device);
    is_usb_mode = USB_NON_MODE;
    p_desc = NULL;
    logPrintf("[NG] usbBegin(): CDC initialization failed\r\n");
    return false;
  }

  is_init = true;
  is_usb_mode = USB_CDC_MODE;
  p_desc = &CDC_Desc;
  logPrintf("[OK] usbBegin()\r\n");
  logPrintf("     USB_CDC\r\n");
  return true;
#else
  return false;
#endif
}

void usbDeInit(void)
{
  if (is_init)
  {
    (void)USBD_Stop(&USBD_Device);
    (void)USBD_DeInit(&USBD_Device);
  }

  is_init = false;
  is_usb_mode = USB_NON_MODE;
  p_desc = NULL;
}

bool usbIsOpen(void)
{
#if HW_USB_CDC == 1
  return cdcIsConnect();
#else
  return false;
#endif
}

bool usbIsConnect(void)
{
  return is_init &&
         USBD_Device.pClassData != NULL &&
         USBD_Device.dev_state == USBD_STATE_CONFIGURED &&
         USBD_Device.dev_config != 0U &&
         USBD_is_connected();
}

UsbMode_t usbGetMode(void)
{
  return is_usb_mode;
}

UsbType_t usbGetType(void)
{
#if HW_USB_CDC == 1
  return (UsbType_t)cdcGetType();
#else
  return USB_CON_CDC;
#endif
}

void USB_LP_IRQHandler(void)
{
  HAL_PCD_IRQHandler(&hpcd_USB_FS);
}

#ifdef _USE_HW_CLI
static void cliUSB(cli_args_t *args)
{
  bool ret = false;

  if (args->argc == 1U && args->isStr(0U, "info"))
  {
    uint16_t vid = 0U;
    uint16_t pid = 0U;
    uint16_t line_bits = (uint16_t)(USB->FNR & (USB_FNR_RXDM | USB_FNR_RXDP));
    const char *line_state = "SE0 (both low)";

    switch (line_bits)
    {
      case USB_FNR_RXDM:
        line_state = "D- high (low-speed J)";
        break;

      case USB_FNR_RXDP:
        line_state = "D+ high (full-speed J)";
        break;

      case (USB_FNR_RXDM | USB_FNR_RXDP):
        line_state = "SE1 (invalid: both high)";
        break;

      default:
        break;
    }

    if (p_desc != NULL)
    {
      uint16_t len = 0U;
      uint8_t *p_data = p_desc->GetDeviceDescriptor(USBD_SPEED_FULL, &len);
      if (p_data != NULL && len >= USB_LEN_DEV_DESC)
      {
        vid = ((uint16_t)p_data[9] << 8) | p_data[8];
        pid = ((uint16_t)p_data[11] << 8) | p_data[10];
      }
    }

    cliPrintf("USB VID     : 0x%04X\r\n", vid);
    cliPrintf("USB PID     : 0x%04X\r\n", pid);
    cliPrintf("USB Mode    : %d\r\n", usbGetMode());
    cliPrintf("USB Type    : %d\r\n", usbGetType());
    cliPrintf("USB Connect : %d\r\n", usbIsConnect());
    cliPrintf("USB Open    : %d\r\n", usbIsOpen());
    cliPrintf("USB State   : %d\r\n", USBD_Device.dev_state);
    cliPrintf("HSI48 Ready : %d\r\n",
              (RCC->CRRCR & RCC_CRRCR_HSI48RDY) != 0U ? 1 : 0);
    cliPrintf("D+ Pull-up  : %d\r\n",
              (USB->BCDR & USB_BCDR_DPPU) != 0U ? 1 : 0);
    cliPrintf("PCD State   : %d, error=0x%08lX\r\n",
              hpcd_USB_FS.State,
              (unsigned long)hpcd_USB_FS.ErrorCode);
    cliPrintf("IRQ Enabled : %d\r\n", NVIC_GetEnableIRQ(USB_LP_IRQn));
    cliPrintf("USB REG     : CNTR=%04X ISTR=%04X FNR=%04X DADDR=%04X BTABLE=%04X\r\n",
              (unsigned int)USB->CNTR,
              (unsigned int)USB->ISTR,
              (unsigned int)USB->FNR,
              (unsigned int)USB->DADDR,
              (unsigned int)USB->BTABLE);
    cliPrintf("USB Line    : %s\r\n", line_state);
    cliPrintf("USB IRQ CNT : reset=%lu setup=%lu in=%lu out=%lu\r\n",
              (unsigned long)usb_diag_reset_count,
              (unsigned long)usb_diag_setup_count,
              (unsigned long)usb_diag_data_in_count,
              (unsigned long)usb_diag_data_out_count);
    cliPrintf("Last SETUP  : %02X %02X %02X %02X %02X %02X %02X %02X\r\n",
              usb_diag_last_setup[0], usb_diag_last_setup[1],
              usb_diag_last_setup[2], usb_diag_last_setup[3],
              usb_diag_last_setup[4], usb_diag_last_setup[5],
              usb_diag_last_setup[6], usb_diag_last_setup[7]);
    ret = true;
  }

#if HW_USB_CDC == 1
  if (args->argc == 1U && args->isStr(0U, "tx"))
  {
    uint32_t pre_time = millis();
    uint32_t tx_cnt = 0U;

    while (cliKeepLoop())
    {
      if (millis() - pre_time >= 1000U)
      {
        pre_time = millis();
        logPrintf("tx : %lu KB/s\r\n", (unsigned long)(tx_cnt / 1024U));
        tx_cnt = 0U;
      }
      tx_cnt += cdcWrite((const uint8_t *)"123456789012345678901234567890\n", 31U);
    }
    ret = true;
  }

  if (args->argc == 1U && args->isStr(0U, "rx"))
  {
    uint32_t pre_time = millis();
    uint32_t rx_cnt = 0U;

    while (cliKeepLoop())
    {
      if (millis() - pre_time >= 1000U)
      {
        pre_time = millis();
        logPrintf("rx : %lu KB/s\r\n", (unsigned long)(rx_cnt / 1024U));
        rx_cnt = 0U;
      }

      uint32_t rx_len = cdcAvailable();
      for (uint32_t i = 0U; i < rx_len; i++)
      {
        (void)cdcRead();
      }
      rx_cnt += rx_len;
    }
    ret = true;
  }
#endif

  if (!ret)
  {
    cliPrintf("usb info\r\n");
#if HW_USB_CDC == 1
    cliPrintf("usb tx\r\n");
    cliPrintf("usb rx\r\n");
#endif
  }
}
#endif

#endif
