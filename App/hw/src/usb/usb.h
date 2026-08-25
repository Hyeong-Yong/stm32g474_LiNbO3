#ifndef APP_HW_USB_H_
#define APP_HW_USB_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "hw_def.h"

#ifdef _USE_HW_USB

#include "usbd_core.h"
#include "usbd_desc.h"

#if HW_USB_CDC == 1
#include "usbd_cdc.h"
#include "usbd_cdc_if.h"
#endif

typedef enum
{
  USB_NON_MODE,
  USB_CDC_MODE,
  USB_MSC_MODE,
  USB_HID_MODE,
  USB_CMP_MODE,
} UsbMode_t;

typedef enum
{
  USB_CON_CDC = 0,
  USB_CON_CLI,
  USB_CON_CAN,
  USB_CON_ESP,
  USB_CON_HID,
} UsbType_t;

bool usbInit(void);
bool usbBegin(UsbMode_t usb_mode);
void usbDeInit(void);
bool usbIsOpen(void);
bool usbIsConnect(void);
UsbMode_t usbGetMode(void);
UsbType_t usbGetType(void);

#endif

#ifdef __cplusplus
}
#endif

#endif
