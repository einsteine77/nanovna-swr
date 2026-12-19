# NanoVNA-SWR

**A simple SWR meter firmware for the NanoVNA-H.** Power on, connect your antenna, read the SWR. That's all.

<p align="center">
  <img src="docs/images/nanovna-swr-screen.png" alt="NanoVNA-SWR main screen: 2 m band, SWR 1.12 at 146.200 MHz, SWR curve with 1.5 and 2.0 reference lines" width="560">
  <br>
  <sub>The SWR screen, rendered from the firmware's own drawing code with a sample 2 m antenna sweep.</sub>
</p>

NanoVNA-SWR is built on [DiSlord's NanoVNA-D](https://github.com/DiSlord/NanoVNA-D) 1.2.52. It boots straight into a large SWR readout with band presets, and calibration walks you through each step on screen. The full VNA is still there when you need it.

By Jer, N2UGS. **[Download the latest release →](https://github.com/einsteine77/nanovna-swr/releases/latest)**

---

## Why

A stock NanoVNA can do a great deal, but checking an antenna means digging through menus, setting up traces and remembering which connector each calibration standard goes on. This firmware turns the unit into a one-job tool: it shows the SWR right away, colour-coded so you can read it at a glance.

## Features

| | |
|---|---|
| **SWR first** | Boots to a large SWR readout at the marker, shown in green below 1.5, amber from 1.5 to 2.0 and red above 2.0, with the SWR curve underneath. |
| **Zoomable graph** | The top of the graph can be 2.0, 3.0 (the default), 5.0 or 10, so you can see the detail near 1:1. Tap the scale numbers to change it. |
| **Band presets** | 160, 80, 60, 40, 30, 20, 17, 15, 12, 10 and 6 m, 2 m, 1.25 m and 70 cm, plus a Custom start/stop range. |
| **Guided calibration** | Step-by-step screens with an arrow pointing to **CH0** take you through OPEN → SHORT → LOAD. One 1–450 MHz calibration covers every band. Cancelling halfway keeps your old calibration. |
| **Remembers settings** | Calibration, band and graph top are kept after power-off. |
| **Full VNA on tap** | Hold the button for the stock NanoVNA-D screens, and hold again to come back. USB still works with NanoVNA-Saver. |
| **Lean** | The SD card, measurement add-ons, remote desktop and smoothing are removed. The image is 76 KB, against 95 KB for stock. |

## Controls

| On the SWR screen | Does |
|---|---|
| Turn the jog switch | Move the marker |
| Press | Open the band list |
| Hold (half a second) | Menu: **Calibrate** / **Graph top** / **Full VNA menu** / **Back** |
| Tap the scale numbers (right edge of the graph) | Graph top: 3.0 → 5.0 → 10 → 2.0 |
| Tap the graph | Put the marker there |
| Tap the band name | Open the band list |

When the marker is left alone, it follows the lowest SWR point and the screen says **at lowest**. Once you move it, the screen says **marker**.

## Getting started

1. **Download** `NanoVNA-SWR.H.bin` from the [latest release](https://github.com/einsteine77/nanovna-swr/releases/latest) or from [`release/`](release/).
2. **Flash** it. On Windows you need Zadig (once) and then WebDFU in Chrome or Edge, with nothing else to install. Full steps are in **[release/FLASHING.md](release/FLASHING.md)**.
3. **Calibrate.** The first boot shows a red *NOT CALIBRATED* banner. Hold the button → **Calibrate**, then fit OPEN, SHORT and LOAD on CH0 (the left port) as the arrows show.
4. **Measure.** Press the button, pick your band, and connect the antenna.

> **Hardware:** NanoVNA-H with an STM32F072 (320×240 screen) **only**. It is not for the H4, the V2/SAA2 or the NanoVNA-F.
> The STM32 DFU bootloader is in ROM, so a failed flash can always be redone. A stock NanoVNA-D image built from the same source is in [`release/`](release/) if you want to go back.

## Building

```sh
sudo apt install gcc-arm-none-eabi libnewlib-arm-none-eabi
TARGET=F072 make                 # firmware → build/H.bin  (adds -DNANOVNA_SWR)
make -C tests                    # host unit tests for the SWR logic
tools/render_screen/render.sh    # regenerate the README screen image
```

| File | What it holds |
|---|---|
| [`swr_logic.c`](swr_logic.c) / [`.h`](swr_logic.h) | Band table, SWR colour classes, graph scaling and the calibration wizard state machine. Pure C, unit-tested on the PC by [`tests/`](tests/). |
| [`vna_modules/swr_mode.c`](vna_modules/swr_mode.c) | The SWR screens and input handling. It is included from `ui.c`. |
| [`nanovna.h`](nanovna.h) | The `NANOVNA_SWR` trim profile, plus two config bytes for the band and graph top. |
| [`tools/render_screen/`](tools/render_screen/) | Compiles the real `swr_mode.c` drawing code on the PC and writes the README image. |
| [`docs/superpowers/`](docs/superpowers/) | Design and implementation plan. |

The F303 (NanoVNA-H4) build is untouched upstream code.

## Known limits

- A Custom range isn't restored after a power cycle. It comes back as the 1–450 MHz calibration span.
- The screen redraws after each sweep, so there's slight flicker.
- On MS5351-based units, readings above about 300 MHz need the chip set under Full VNA menu → CONFIG → EXPERT SETTINGS → MORE → MODE.

## Credits and licence

This is a fork of [NanoVNA-D](https://github.com/DiSlord/NanoVNA-D) by Dmitry (DiSlord), which grew out of the original [NanoVNA](https://github.com/ttrftech/NanoVNA) by edy555 (TT@HITAR) and hugen79. Their work does all the hard RF and DSP; this project adds a friendlier face. The upstream README is kept as [`README-NanoVNA-D.md`](README-NanoVNA-D.md).

Released under the **GNU General Public License v3**, the same as upstream. See [`LICENSE`](LICENSE).

73 de N2UGS

---

[![Buy Me a Coffee](https://img.shields.io/badge/Buy%20me%20a%20coffee-FFDD00?logo=buymeacoffee&logoColor=black)](https://buymeacoffee.com/jmedinacs)
