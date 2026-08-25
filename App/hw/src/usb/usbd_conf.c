#include "main.h"
#include "usbd_core.h"
#include "usbd_cdc.h"

#include <stdbool.h>

PCD_HandleTypeDef hpcd_USB_FS;

static bool is_connected = false;

volatile uint32_t usb_diag_reset_count = 0U;
volatile uint32_t usb_diag_setup_count = 0U;
volatile uint32_t usb_diag_data_in_count = 0U;
volatile uint32_t usb_diag_data_out_count = 0U;
volatile uint8_t usb_diag_last_setup[8] = {0U};

bool USBD_is_connected(void)
{
  return is_connected;
}

void HAL_PCD_SetupStageCallback(PCD_HandleTypeDef *hpcd)
{
  const uint8_t *setup = (const uint8_t *)hpcd->Setup;
  usb_diag_setup_count++;
  for (uint32_t i = 0U; i < sizeof(usb_diag_last_setup); i++)
  {
    usb_diag_last_setup[i] = setup[i];
  }
  USBD_LL_SetupStage((USBD_HandleTypeDef *)hpcd->pData, (uint8_t *)hpcd->Setup);
}

void HAL_PCD_DataOutStageCallback(PCD_HandleTypeDef *hpcd, uint8_t epnum)
{
  usb_diag_data_out_count++;
  USBD_LL_DataOutStage((USBD_HandleTypeDef *)hpcd->pData,
                       epnum,
                       hpcd->OUT_ep[epnum].xfer_buff);
}

void HAL_PCD_DataInStageCallback(PCD_HandleTypeDef *hpcd, uint8_t epnum)
{
  usb_diag_data_in_count++;
  USBD_LL_DataInStage((USBD_HandleTypeDef *)hpcd->pData,
                      epnum,
                      hpcd->IN_ep[epnum].xfer_buff);
}

void HAL_PCD_SOFCallback(PCD_HandleTypeDef *hpcd)
{
  USBD_LL_SOF((USBD_HandleTypeDef *)hpcd->pData);
}

void HAL_PCD_ResetCallback(PCD_HandleTypeDef *hpcd)
{
  usb_diag_reset_count++;
  is_connected = false;
  USBD_LL_SetSpeed((USBD_HandleTypeDef *)hpcd->pData, USBD_SPEED_FULL);
  USBD_LL_Reset((USBD_HandleTypeDef *)hpcd->pData);
}

void HAL_PCD_SuspendCallback(PCD_HandleTypeDef *hpcd)
{
  is_connected = false;
  USBD_LL_Suspend((USBD_HandleTypeDef *)hpcd->pData);
}

void HAL_PCD_ResumeCallback(PCD_HandleTypeDef *hpcd)
{
  USBD_LL_Resume((USBD_HandleTypeDef *)hpcd->pData);
}

void HAL_PCD_ISOOUTIncompleteCallback(PCD_HandleTypeDef *hpcd, uint8_t epnum)
{
  USBD_LL_IsoOUTIncomplete((USBD_HandleTypeDef *)hpcd->pData, epnum);
}

void HAL_PCD_ISOINIncompleteCallback(PCD_HandleTypeDef *hpcd, uint8_t epnum)
{
  USBD_LL_IsoINIncomplete((USBD_HandleTypeDef *)hpcd->pData, epnum);
}

void HAL_PCD_ConnectCallback(PCD_HandleTypeDef *hpcd)
{
  USBD_LL_DevConnected((USBD_HandleTypeDef *)hpcd->pData);
}

void HAL_PCD_DisconnectCallback(PCD_HandleTypeDef *hpcd)
{
  is_connected = false;
  USBD_LL_DevDisconnected((USBD_HandleTypeDef *)hpcd->pData);
}

USBD_StatusTypeDef USBD_LL_Init(USBD_HandleTypeDef *pdev)
{
  if (pdev == NULL || pdev->id != DEVICE_FS)
  {
    return USBD_FAIL;
  }

  /* The G474 uses the USB device FS peripheral and packet memory area (PMA). */
  hpcd_USB_FS.pData = pdev;
  pdev->pData = &hpcd_USB_FS;

  hpcd_USB_FS.Instance = USB;
  hpcd_USB_FS.Init.dev_endpoints = 8U;
  hpcd_USB_FS.Init.speed = PCD_SPEED_FULL;
  hpcd_USB_FS.Init.phy_itface = PCD_PHY_EMBEDDED;
  hpcd_USB_FS.Init.Sof_enable = ENABLE;
  hpcd_USB_FS.Init.low_power_enable = DISABLE;
  hpcd_USB_FS.Init.lpm_enable = DISABLE;
  hpcd_USB_FS.Init.battery_charging_enable = DISABLE;

  if (HAL_PCD_Init(&hpcd_USB_FS) != HAL_OK)
  {
    return USBD_FAIL;
  }

  if (HAL_PCDEx_PMAConfig(&hpcd_USB_FS, 0x00U, PCD_SNG_BUF, 0x14U) != HAL_OK ||
      HAL_PCDEx_PMAConfig(&hpcd_USB_FS, 0x80U, PCD_SNG_BUF, 0x54U) != HAL_OK ||
      HAL_PCDEx_PMAConfig(&hpcd_USB_FS, CDC_IN_EP, PCD_SNG_BUF, 0x94U) != HAL_OK ||
      HAL_PCDEx_PMAConfig(&hpcd_USB_FS, CDC_OUT_EP, PCD_SNG_BUF, 0xD4U) != HAL_OK ||
      HAL_PCDEx_PMAConfig(&hpcd_USB_FS, CDC_CMD_EP, PCD_SNG_BUF, 0x114U) != HAL_OK)
  {
    return USBD_FAIL;
  }

  return USBD_OK;
}

USBD_StatusTypeDef USBD_LL_DeInit(USBD_HandleTypeDef *pdev)
{
  is_connected = false;
  return (HAL_PCD_DeInit((PCD_HandleTypeDef *)pdev->pData) == HAL_OK) ? USBD_OK : USBD_FAIL;
}

USBD_StatusTypeDef USBD_LL_Start(USBD_HandleTypeDef *pdev)
{
  PCD_HandleTypeDef *hpcd;

  if (pdev == NULL || pdev->pData == NULL)
  {
    return USBD_FAIL;
  }

  hpcd = (PCD_HandleTypeDef *)pdev->pData;

  /*
   * On the STM32G4 USB device peripheral DADDR.EF must already be set when
   * the D+ pull-up is connected.  HAL_PCD_Start() enables interrupts and the
   * pull-up, but it does not enable the USB function; the HAL normally does
   * that only after receiving the first bus-reset IRQ.  Some hosts issue the
   * reset before that path can run and report "port reset failed".
   */
  if (HAL_PCD_SetAddress(hpcd, 0U) != HAL_OK)
  {
    return USBD_FAIL;
  }

  return (HAL_PCD_Start(hpcd) == HAL_OK) ? USBD_OK : USBD_FAIL;
}

USBD_StatusTypeDef USBD_LL_Stop(USBD_HandleTypeDef *pdev)
{
  is_connected = false;
  return (HAL_PCD_Stop((PCD_HandleTypeDef *)pdev->pData) == HAL_OK) ? USBD_OK : USBD_FAIL;
}

USBD_StatusTypeDef USBD_LL_OpenEP(USBD_HandleTypeDef *pdev,
                                  uint8_t ep_addr,
                                  uint8_t ep_type,
                                  uint16_t ep_mps)
{
  HAL_StatusTypeDef status = HAL_PCD_EP_Open((PCD_HandleTypeDef *)pdev->pData,
                                             ep_addr,
                                             ep_mps,
                                             ep_type);
  return (status == HAL_OK) ? USBD_OK : USBD_FAIL;
}

USBD_StatusTypeDef USBD_LL_CloseEP(USBD_HandleTypeDef *pdev, uint8_t ep_addr)
{
  return (HAL_PCD_EP_Close((PCD_HandleTypeDef *)pdev->pData, ep_addr) == HAL_OK)
             ? USBD_OK
             : USBD_FAIL;
}

USBD_StatusTypeDef USBD_LL_FlushEP(USBD_HandleTypeDef *pdev, uint8_t ep_addr)
{
  return (HAL_PCD_EP_Flush((PCD_HandleTypeDef *)pdev->pData, ep_addr) == HAL_OK)
             ? USBD_OK
             : USBD_FAIL;
}

USBD_StatusTypeDef USBD_LL_StallEP(USBD_HandleTypeDef *pdev, uint8_t ep_addr)
{
  return (HAL_PCD_EP_SetStall((PCD_HandleTypeDef *)pdev->pData, ep_addr) == HAL_OK)
             ? USBD_OK
             : USBD_FAIL;
}

USBD_StatusTypeDef USBD_LL_ClearStallEP(USBD_HandleTypeDef *pdev, uint8_t ep_addr)
{
  return (HAL_PCD_EP_ClrStall((PCD_HandleTypeDef *)pdev->pData, ep_addr) == HAL_OK)
             ? USBD_OK
             : USBD_FAIL;
}

uint8_t USBD_LL_IsStallEP(USBD_HandleTypeDef *pdev, uint8_t ep_addr)
{
  PCD_HandleTypeDef *hpcd = (PCD_HandleTypeDef *)pdev->pData;

  if ((ep_addr & 0x80U) != 0U)
  {
    return hpcd->IN_ep[ep_addr & 0x7FU].is_stall;
  }
  return hpcd->OUT_ep[ep_addr & 0x7FU].is_stall;
}

USBD_StatusTypeDef USBD_LL_SetUSBAddress(USBD_HandleTypeDef *pdev, uint8_t dev_addr)
{
  HAL_StatusTypeDef status = HAL_PCD_SetAddress((PCD_HandleTypeDef *)pdev->pData, dev_addr);
  if (status == HAL_OK)
  {
    is_connected = (dev_addr != 0U);
    return USBD_OK;
  }
  return USBD_FAIL;
}

USBD_StatusTypeDef USBD_LL_Transmit(USBD_HandleTypeDef *pdev,
                                    uint8_t ep_addr,
                                    uint8_t *pbuf,
                                    uint32_t size)
{
  return (HAL_PCD_EP_Transmit((PCD_HandleTypeDef *)pdev->pData,
                              ep_addr,
                              pbuf,
                              size) == HAL_OK)
             ? USBD_OK
             : USBD_FAIL;
}

USBD_StatusTypeDef USBD_LL_PrepareReceive(USBD_HandleTypeDef *pdev,
                                          uint8_t ep_addr,
                                          uint8_t *pbuf,
                                          uint32_t size)
{
  return (HAL_PCD_EP_Receive((PCD_HandleTypeDef *)pdev->pData,
                             ep_addr,
                             pbuf,
                             size) == HAL_OK)
             ? USBD_OK
             : USBD_FAIL;
}

uint32_t USBD_LL_GetRxDataSize(USBD_HandleTypeDef *pdev, uint8_t ep_addr)
{
  return HAL_PCD_EP_GetRxCount((PCD_HandleTypeDef *)pdev->pData, ep_addr);
}

void *USBD_static_malloc(uint32_t size)
{
  static uint32_t mem[(sizeof(USBD_CDC_HandleTypeDef) / sizeof(uint32_t)) + 1U];
  (void)size;
  return mem;
}

void USBD_static_free(void *p)
{
  (void)p;
}

void USBD_LL_Delay(uint32_t delay_ms)
{
  HAL_Delay(delay_ms);
}
