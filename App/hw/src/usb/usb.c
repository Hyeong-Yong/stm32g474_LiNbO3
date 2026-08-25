/*
 * usb.c
 *
 *  Created on: 2018. 3. 16.
 *      Author: HanCheol Cho
 */


#include "usb.h"
#include "cdc.h"
#include "cli.h"


#ifdef _USE_HW_USB


static bool is_init = false;
static UsbMode_t is_usb_mode = USB_NON_MODE;

USBD_HandleTypeDef hUsbDeviceFS;
extern PCD_HandleTypeDef hpcd_USB_FS;



#ifdef _USE_HW_CLI
static void cliUSB(cli_args_t *args);
#endif




bool usbInit(void)
{
  RCC_CRSInitTypeDef crs_init = {0};

  /* Keep HSI48 within the USB full-speed clock tolerance using USB SOF. */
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
  is_init = false;
  is_usb_mode = USB_NON_MODE;

  if (usb_mode != USB_CDC_MODE)
  {
    logPrintf("[NG] usbBegin(): unsupported mode %d\r\n", usb_mode);
    return false;
  }

  if (!cdcIsInit() && !cdcInit())
  {
    logPrintf("[NG] usbBegin(): CDC buffer initialization failed\r\n");
    return false;
  }

  if (USBD_Init(&hUsbDeviceFS, &CDC_Desc, DEVICE_FS) != USBD_OK ||
      USBD_RegisterClass(&hUsbDeviceFS, USBD_CDC_CLASS) != USBD_OK ||
      USBD_CDC_RegisterInterface(&hUsbDeviceFS, &USBD_Interface_fops_FS) != USBD_OK ||
      USBD_Start(&hUsbDeviceFS) != USBD_OK)
  {
    (void)USBD_DeInit(&hUsbDeviceFS);
    logPrintf("[NG] usbBegin(): USB CDC initialization failed\r\n");
    return false;
  }

  is_init = true;
  is_usb_mode = USB_CDC_MODE;
  logPrintf("[OK] usbBegin()\r\n");
  logPrintf("     USB_CDC\r\n");
  return true;
}

void usbDeInit(void)
{
  if (is_init == true)
  {
    (void)USBD_Stop(&hUsbDeviceFS);
    (void)USBD_DeInit(&hUsbDeviceFS);
  }

  is_init = false;
  is_usb_mode = USB_NON_MODE;
}

bool usbIsOpen(void)
{
  return cdcIsConnect();
}

bool usbIsConnect(void)
{
  if (hUsbDeviceFS.pClassData == NULL)
  {
    return false;
  }
  if (hUsbDeviceFS.dev_state != USBD_STATE_CONFIGURED)
  {
    return false;
  }
  if (hUsbDeviceFS.dev_config == 0)
  {
    return false;
  }
  if (USBD_is_connected() == false)
  {
    return false;
  }

  return true;
}

UsbMode_t usbGetMode(void)
{
  return is_usb_mode;
}

UsbType_t usbGetType(void)
{
  return (UsbType_t)cdcGetType();
}

void USB_LP_IRQHandler(void)
{
  HAL_PCD_IRQHandler(&hpcd_USB_FS);
}


#ifdef _USE_HW_CLI
static void cliUSB(cli_args_t *args)
{
  bool ret = false;

  if (args->argc == 1 && args->isStr(0, "info") == true)
  {
    while(cliKeepLoop())
    {
      cliPrintf("USB Mode    : %d\n", usbGetMode());
      cliPrintf("USB Type    : %d\n", usbGetType());
      cliPrintf("USB Connect : %d\n", usbIsConnect());
      cliPrintf("USB Open    : %d\n", usbIsOpen());
      cliPrintf("\x1B[%dA", 4);
      delay(100);
    }
    cliPrintf("\x1B[%dB", 4);

    ret = true;
  }

  if (args->argc == 1 && args->isStr(0, "tx") == true)
  {
    uint32_t pre_time;
    uint32_t tx_cnt = 0;
    uint32_t sent_len = 0;

    pre_time = millis();
    while(cliKeepLoop())
    {
      if (millis()-pre_time >= 1000)
      {
        pre_time = millis();
        logPrintf("tx : %lu KB/s\n", (unsigned long)(tx_cnt / 1024U));
        tx_cnt = 0;
      }
      sent_len = cdcWrite((uint8_t *)"123456789012345678901234567890\n", 31);
      tx_cnt += sent_len;
    }
    cliPrintf("\x1B[%dB", 2);

    ret = true;
  }

  if (args->argc == 1 && args->isStr(0, "rx") == true)
  {
    uint32_t pre_time;
    uint32_t rx_cnt = 0;
    uint32_t rx_len;

    pre_time = millis();
    while(cliKeepLoop())
    {
      if (millis()-pre_time >= 1000)
      {
        pre_time = millis();
        logPrintf("rx : %lu KB/s\n", (unsigned long)(rx_cnt / 1024U));
        rx_cnt = 0;
      }

      rx_len = cdcAvailable();

      for (uint32_t i = 0U; i < rx_len; i++)
      {
        cdcRead();
      }

      rx_cnt += rx_len;
    }
    cliPrintf("\x1B[%dB", 2);

    ret = true;
  }

  if (ret == false)
  {
    cliPrintf("usb info\n");
    cliPrintf("usb tx\n");
    cliPrintf("usb rx\n");
  }
}
#endif

#endif
