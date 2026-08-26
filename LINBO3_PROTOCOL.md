# LiNbO3 USB Protocol

## Transport

- USB CDC virtual COM port
- Host serial settings: 115200, 8 data bits, no parity, 1 stop bit
- The CDC baud value does not determine USB bulk throughput, but both sides use
  115200 as the connection setting.
- All multi-byte integers are little-endian.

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
| `0x20` | PC to MCU | Read device information |
| `0x81` | MCU to PC | ADC data block |
| `0x90` | MCU to PC | DAC8562 status |
| `0x91` | MCU to PC | DAC waveform status |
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
