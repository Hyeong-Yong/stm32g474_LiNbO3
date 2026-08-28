# LiNbO3 Control

Windows desktop software for the STM32G474 LiNbO3 firmware.

## Requirements

- Windows 10 version 2004 or later
- .NET 8 Desktop Runtime for published framework-dependent builds
- STM32G474 connected as a USB CDC virtual COM port

## Build

```powershell
dotnet restore LiNbO3.sln
dotnet build LiNbO3.sln -c Release
```

## Operation

1. Press **Edit**, open the COM combo box to refresh the available ports,
   select the STM32 virtual COM port, and press **Save**.
2. Press **Connect**.
3. Confirm the device name, firmware version, and 10,000 SPS status at the
   bottom of the window.
4. Use **Acquire Once** or **Start Stream** to receive ADC samples.
5. Use **Clear Chart** to discard the samples currently displayed. Set
   **Time window [s]** from 0.1 to 30 seconds to control the visible X-axis
   duration. Press **Save CSV** to save every sample currently displayed in the
   chart. The file contains sample index, time, and voltage columns.
6. Use **Start CSV** before or during acquisition to record every received
   sample. Stop the recording before closing the program when practical.
7. Enter DAC A/B voltages in volts and use the corresponding apply button.
   **Zero** sets both channels to 0 V.
8. For sine output, select DAC A or B and enter frequency, peak amplitude, and
   offset. The complete waveform must remain within -10 V to +10 V. Frequency
   is limited to 1-1000 Hz with 64 points per cycle.
9. Press **Amplitude Sweep** to open the separate sweep window. The same button
   becomes **Close Sweep** and closes the window when pressed again. The sweep
   applies 0-10 Vpeak in 0.5 V steps at a fixed 0 V offset, captures the chosen
   number of cycles (10 by default), performs a sine fit, and plots applied DAC
   amplitude against measured ADC amplitude. Results can be saved as CSV.

The plot displays the configured recent time window of ADC voltage at 10 frames
per second. CSV writing runs on a separate bounded queue so disk delays do not block
USB reception. Queue drops, packet sequence gaps, and CRC errors are displayed
in the status bar. Connection events, transmitted commands, acknowledgements,
device errors, DAC status, and waveform status are shown in the communication
log.

The ADC DMA remains circular during a sweep. Each firmware command restarts the
ADC timer/DMA boundary and streams only the exact one-shot sample count needed
for that amplitude step, avoiding a large low-frequency capture buffer in MCU
RAM.

See `../LINBO3_PROTOCOL.md` for the binary packet definition.
