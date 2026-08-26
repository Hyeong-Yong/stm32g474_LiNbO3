#ifndef APP_HW_LINBO3_H_
#define APP_HW_LINBO3_H_

#include "hw_def.h"

#define LINBO3_PROTOCOL_VERSION       2U
#define LINBO3_WAVEFORM_POINTS        64U
#define LINBO3_WAVEFORM_MAX_HZ        1000U

typedef enum
{
  LINBO3_INST_ADC_ACQUIRE       = 0x01,
  LINBO3_INST_STREAM_START      = 0x02,
  LINBO3_INST_STREAM_STOP       = 0x03,
  LINBO3_INST_DAC_SET           = 0x10,
  LINBO3_INST_DAC_GET           = 0x11,
  LINBO3_INST_WAVEFORM_START    = 0x12,
  LINBO3_INST_WAVEFORM_STOP     = 0x13,
  LINBO3_INST_SWEEP_CAPTURE_START = 0x14,
  LINBO3_INST_SWEEP_CAPTURE_STOP  = 0x15,
  LINBO3_INST_DEVICE_INFO       = 0x20,
  LINBO3_INST_ADC_DATA          = 0x81,
  LINBO3_INST_DAC_STATUS        = 0x90,
  LINBO3_INST_WAVEFORM_STATUS   = 0x91,
  LINBO3_INST_SWEEP_STATUS      = 0x92,
  LINBO3_INST_DEVICE_INFO_REPLY = 0xA0,
  LINBO3_INST_ACK               = 0xF0,
  LINBO3_INST_ERROR             = 0xFF
} LiNbO3Instruction;

bool LiNbO3Init(void);
void LiNbO3Update(void);
bool LiNbO3IsStreaming(void);
uint32_t LiNbO3GetDroppedBlockCount(void);
void LiNbO3TimerIRQHandler(void);

#endif
