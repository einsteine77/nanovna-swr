# NanoVNA-SWR

A simple SWR meter firmware for the **NanoVNA-H (STM32F072)**, built on [DiSlord's NanoVNA-D](https://github.com/DiSlord/NanoVNA-D) 1.2.52.

It boots straight into a large SWR readout and graph, with ham band presets and a step-by-step calibration that shows you where each standard goes. The full NanoVNA-D VNA screens are still there if you hold the button down.

By Jer, N2UGS.

## Features

- **SWR screen on power-up.** It shows the SWR at the marker in large digits, coloured green below 1.5, amber from 1.5 to 2.0 and red above 2.0, with the SWR curve below.
- **Adjustable graph top.** Choose 2.0, 3.0 (the default), 5.0 or 10, so you can look closely at the area near 1:1.
- **Band presets:** 160, 80, 60, 40, 30, 20, 17, 15, 12, 10, 6, 2 m, 1.25 m and 70 cm, plus a Custom start/stop range.
- **Guided calibration.** On-screen arrows point to CH0 (the left port) for OPEN → SHORT → LOAD. One 1–450 MHz calibration covers every band. Cancelling partway keeps your old calibration.
- **Settings are kept** after power-off: calibration, band and graph top.
- **Full VNA menu:** hold the button to reach it, and hold again to come back. The USB serial shell still works, so NanoVNA-Saver works too.
- **Smaller than stock:** the SD card, measurement add-ons, remote desktop and smoothing are removed. The image is 76 KB, against 95 KB for stock.

## Controls

| On the SWR screen | Does |
|---|---|
| Turn the jog switch | Move the marker |
| Press | Band list |
| Hold (half a second) | Menu: Calibrate / Graph top / Full VNA menu / Back |
| Tap the scale numbers (right edge of the graph) | Change the graph top: 3.0 → 5.0 → 10 → 2.0 |
| Tap the graph | Put the marker there |
| Tap the band name | Band list |

## Download and flash

Ready-to-flash images are in [`release/`](release/):

- `NanoVNA-SWR.H.bin`: this firmware (NanoVNA-H / F072 only)
- `NanoVNA-D-stock-794c04b.H.bin`: stock NanoVNA-D 1.2.52 built from the same source, for going back
- `SHA256SUMS`

Step-by-step Windows instructions, using Zadig and WebDFU in Chrome or Edge with nothing else to install, are in [`release/FLASHING.md`](release/FLASHING.md). The STM32 DFU bootloader is in ROM, so a failed flash can always be redone.

## Build

```
sudo apt install gcc-arm-none-eabi libnewlib-arm-none-eabi
TARGET=F072 make            # SWR build (adds -DNANOVNA_SWR)
make -C tests               # host unit tests for the SWR logic
```

Where the SWR code lives:

| File | What it holds |
|---|---|
| `swr_logic.c/.h` | Band table, SWR classification, plot scaling and the calibration wizard state machine. Pure C, unit-tested on the PC by `tests/test_swr_logic.c`. |
| `vna_modules/swr_mode.c` | The SWR screens and input handling. It is included from `ui.c`. |
| `nanovna.h` | The `NANOVNA_SWR` trim profile, plus two config bytes for the band and graph top. |
| `docs/superpowers/` | Design and implementation plan. |

The F303 (NanoVNA-H4) build is unchanged from upstream.

## Known limits

- A Custom range isn't restored after a power cycle. It comes back as the 1–450 MHz calibration span.
- The screen redraws after every sweep, so there is slight flicker.
- Above 300 MHz on MS5351-based units, set the chip under Full VNA menu → CONFIG → EXPERT SETTINGS → MORE → MODE.

## Credits and licence

This is a fork of [NanoVNA-D](https://github.com/DiSlord/NanoVNA-D) by Dmitry (DiSlord), which descends from the original [NanoVNA](https://github.com/ttrftech/NanoVNA) by edy555 (TT@HITAR) and hugen79. The original NanoVNA-D README is kept as [`README-NanoVNA-D.md`](README-NanoVNA-D.md).

It is licensed under the **GNU General Public License v3**, the same as upstream. See [`LICENSE`](LICENSE).
