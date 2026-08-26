# LiNbO3 USB Protocol

## Transport

- USB CDC virtual COM port
- Host serial settings: 115200, 8 data bits, no parity, 1 stop bit
- The CDC baud value does not determine USB bulk throughput, but both sides use
  115200 as the connection setting.
- All multi-byte integers are little-endian.
- Protocol version 2 adds synchronized amplitude sweep capture commands.

## Packet format

| Offset | Size | Field |
|---:|---:|---|
| 0 | 1 | STX (`0x02`) |
| 1 | 2 | Length = 2 length bytes + 1 instruction byte + payload bytes |
| 3 | 1 | Instruction |
| 4 | N | Payload |
| 4+N | 2 | CRC16, low byte first |
| 6+N | 1 | ETX (`0x03`) |

CRC16 uses polynomial `0x8005`, initial value `0x0000`, no reflection, and no
final XOR. It covers STX, Length, Instruction, and Payload.

## Instructions

| Value | Direction | Description |
|---:|---|---|
| `0x01` | PC to MCU | Acquire the next ADC block once |
| `0x02` | PC to MCU | Start ADC streaming |
| `0x03` | PC to MCU | Stop ADC streaming |
| `0x10` | PC to MCU | Set DAC8562 output |
| `0x11` | PC to MCU | Read DAC8562 state |
| `0x12` | PC to MCU | Start DAC sine waveform |
| `0x13` | PC to MCU | Stop DAC sine waveform |
| `0x14` | PC to MCU | Start synchronized sine/ADC sweep-stage capture |
| `0x15` | PC to MCU | Stop sweep-stage capture |
| `0x20` | PC to MCU | Read device information |
| `0x81` | MCU to PC | ADC data block |
| `0x90` | MCU to PC | DAC8562 status |
| `0x91` | MCU to PC | DAC waveform status |
| `0x92` | MCU to PC | Sweep-stage capture status |
| `0xA0` | MCU to PC | Device information |
| `0xF0` | MCU to PC | Command acknowledgement |
| `0xFF` | MCU to PC | Command error |

## ADC data payload (`0x81`)

| Offset | Size | Type | Field |
|---:|---:|---|---|
| 0 | 4 | `uint32` | DMA sequence |
| 4 | 8 | `uint64` | First sample index |
| 12 | 4 | `uint32` | Sample rate in Hz |
| 16 | 2 | `uint16` | Number of samples |
| 18 | 1 | `uint8` | ADC resolution in bits |
| 19 | 1 | `uint8` | ADC channel |
| 20 | 4 | `uint32` | Dropped ADC block count |
| 24 | 2*N | `uint16[]` | Right-aligned ADC samples |

The initial implementation samples ADC1 channel 1 at 10,000 samples/second and
sends 100 samples per block. The nominal payload rate is 20 kB/s.

## DAC set payload (`0x10`)

| Offset | Size | Type | Field |
|---:|---:|---|---|
| 0 | 1 | `uint8` | Channel: 0=A, 1=B, 2=A and B |
| 1 | 4 | `int32` | Output in millivolts, -10000 to +10000 |

The response is a DAC status packet. Its payload is status (`uint8`), channel A
millivolts (`int32`), and channel B millivolts (`int32`).

The supported DC command range is -10,000 to +10,000 mV. This is the intended
output range after the external bipolar amplifier; the DAC8562 IC output itself
is unipolar.

## Sine waveform start payload (`0x12`)

| Offset | Size | Type | Field |
|---:|---:|---|---|
| 0 | 1 | `uint8` | Channel: 0=A, 1=B |
| 1 | 4 | `uint32` | Frequency in millihertz |
| 5 | 4 | `int32` | Peak amplitude in millivolts |
| 9 | 4 | `int32` | DC offset in millivolts |

The firmware uses TIM7 and a 64-point lookup table. Frequency is limited to
1-1000 Hz. At 1000 Hz the DAC update rate is 64 kUpdates/s. The command is
rejected unless `offset - amplitude >= -10 V` and
`offset + amplitude <= +10 V`.

The `0x91` response contains status, running state, channel, point count,
frequency, amplitude, and offset. Stopping a waveform leaves the selected
channel at its configured offset. A manual DAC command stops waveform output.

## Sweep-stage capture start payload (`0x14`)

| Offset | Size | Type | Field |
|---:|---:|---|---|
| 0 | 1 | `uint8` | DAC channel: 0=A, 1=B |
| 1 | 4 | `uint32` | Frequency in millihertz |
| 5 | 4 | `int32` | Peak amplitude in millivolts, 0 to 10000 |
| 9 | 2 | `uint16` | Number of cycles, 1 to 100 |

The offset is fixed at 0 V. The firmware starts the DAC waveform, restarts the
TIM6-triggered ADC DMA boundary, and returns state `capturing`. ADC packets then
contain exactly `ceil(sample_rate * cycles / frequency)` samples. The last ADC
packet may therefore contain fewer than 100 samples. The waveform stops at 0 V
before the firmware returns state `complete`.

DMA remains in circular mode. The sweep state machine provides logical one-shot
capture by counting transmitted samples, so the MCU does not need enough RAM to
hold an entire low-frequency capture.

## Sweep status payload (`0x92`)

| Offset | Size | Type | Field |
|---:|---:|---|---|
| 0 | 1 | `uint8` | Status: 0=success |
| 1 | 1 | `uint8` | State: 0=idle, 1=capturing, 2=complete, 3=cancelled, 4=error |
| 2 | 1 | `uint8` | DAC channel |
| 3 | 1 | `uint8` | Requested cycles |
| 4 | 4 | `uint32` | Frequency in millihertz |
| 8 | 4 | `int32` | Applied peak amplitude in millivolts |
| 12 | 4 | `uint32` | Target sample count |
| 16 | 4 | `uint32` | Captured sample count |
| 20 | 4 | `uint32` | Dropped ADC block count |

## Error codes

The ACK and ERROR payloads contain the request instruction followed by a status
code.

| Status | Meaning |
|---:|---|
| 0 | Success |
| 1 | Invalid payload length |
| 2 | Invalid DAC channel/value or SPI failure |
| 3 | Unsupported instruction |
| 4 | Invalid waveform channel, frequency, amplitude, or offset |
| 5 | ADC block lost during a synchronized sweep capture |
| 6 | USB transmission failed during a synchronized sweep capture |
