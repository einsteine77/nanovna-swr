# NanoVNA SWR Mode: Design

Date: 2026-12-10
Owner: Jer (N2UGS)
Target: NanoVNA-H, STM32F072xB (128 KB flash), currently on hugen firmware 0.4.0-3-ge04d3af (Nov 2019), USB serial on COM3 of jer-hp-laptop.

## Intent

Jer wants a NanoVNA that just measures SWR: it powers up showing SWR, and calibration walks him through each step on screen with arrows pointing at the correct connector. He doesn't need the rest of the VNA features in day-to-day use.

## Goals

- The unit boots straight into an SWR screen: a large SWR number at the marker frequency, the SWR curve across the band, and the band name and frequency.
- Band presets can be picked with the jog switch or by touch.
- A guided calibration wizard: a full-screen picture of the unit with an arrow to the CH0 (left) port. The steps are OPEN → SHORT → LOAD → saved. Each step says what to connect and waits for a tap or a jog-switch press.
- Calibrate once and the calibration covers every preset.
- Calibration and the last band are kept through power cycles.

## Non-goals

- S21/THRU measurements, TDR, the Smith chart, LC matching, cable and resonance measurement modules, SD card features, remote desktop.
- Support for the H4 (F303) or V2. This build is for the F072 NanoVNA-H only.

## Anti-goals (a failure even if it technically works)

- SWR readings that are less accurate than stock NanoVNA-D at the same settings.
- A wizard that can be completed in the wrong order, or that leaves a half-applied calibration without saying so.
- Bricking. This can't happen in a way that locks Jer out, because DFU runs from the STM32 ROM bootloader. Even so, the flashing steps must be written clearly.

## Constraints

- 128 KB flash on the F072. Stock NanoVNA-D for the F072 is already near full, so space for the wizard has to come from compiling out features.
- Screen: 320×240 (ILI9341/ST7789) with a resistive touch panel and a 3-way jog switch.
- Oscillator: Si5351. This is a late-2019 unit and its 0.4.0 firmware has no MODE setting. NanoVNA-D defaults to Si5351, so no change is needed. If readings look wrong above about 300 MHz, check whether the unit actually has an MS5351.
- Flashing is done on Windows in DFU mode (USB ID 0483:df11), which needs the WinUSB driver. Jer starts DFU from the old firmware's CONFIG → DFU menu, or by holding the jog switch while powering on.

## Approaches considered

1. **Fork NanoVNA-D v1.2.46 and add an SWR UI mode (chosen by Jer).** Keeps DiSlord's maintained measurement and calibration code and adds our own screens on top.
2. **Flash stock NanoVNA-D unmodified.** Zero development work, but there's no guided calibration and no dedicated SWR screen. It stays the fallback image if the custom build misbehaves.
3. **Write SWR-only firmware from scratch.** Rejected: it would mean re-implementing the Si5351 control, the DSP and the calibration math for no gain.

## Design

**Base:** DiSlord/NanoVNA-D master (794c04b, Jul 2026), which includes v1.2.46. The build is `TARGET=F072`.

**Trimming (in nanovna.h, F072 only):** turn off `__VNA_MEASURE_MODULE__` and its submodules, `__USE_SD_CARD__` and its submodules, `__REMOTE_DESKTOP__`, `__CAPTURE_RLE8__`, `__USE_SMOOTH__` and `__DIGIT_SEPARATOR__`. Remove the TDR and Smith-chart trace formats if they can be separated out. Keep the USB serial shell, so NanoVNA-Saver and remote commands still work, and keep `__DFU_SOFTWARE_MODE__`, so the unit can be put into DFU from the menu for future reflashes.

**New UI mode `UI_SWR`** (added to the `ui_handler[]` table in ui.c, and the default after boot):
- Top line: the band name and the marker frequency.
- Centre: a large SWR value. Green below 1.5, amber up to 2.0, red above 2.0.
- Bottom 60%: the SWR trace with lines at 1.5 and 2.0, a marker at the lowest SWR point, and the band edges labelled.
- Jog left/right: move the marker. Jog press: open the band list. Long press (500 ms, the existing `EVT_BUTTON_DOWN_LONG`): open a small menu with Calibrate, Full VNA menu and Back.
- Touch: tapping the trace moves the marker there, and tapping the band name opens the band list.

**Band presets** (Jer can change this list): 160, 80, 60, 40, 30, 20, 17, 15, 12, 10, 6, 2 m, 1.25 m, 70 cm, plus Custom (start and stop entered on the keypad). Each preset sets its start and stop frequencies and 101 points.

**Calibration wizard** (`UI_SWR` sub-state):
- The wizard calibrates over a single wide span, 1 MHz–450 MHz with 101 points, and band presets interpolate from it. NanoVNA-D already interpolates calibration when the sweep is inside the calibrated range. This is my call, so there's only one calibration to do instead of one per band.
- Screen layout: a simple drawing of the NanoVNA-H front with CH0 and CH1 labelled. A large arrow points to CH0 and the standard to fit is shown as text, for example "Connect OPEN to CH0 (left port)".
- The steps call the existing functions in order: `cal_collect(CAL_OPEN)`, `cal_collect(CAL_SHORT)`, `cal_collect(CAL_LOAD)`, `cal_done()`, then the calibration is saved to slot 0. Each step shows "Measuring..." and a tick when it's done.
- Cancel is available on every step and leaves the previous calibration as it was. The new calibration is applied only after LOAD succeeds and `cal_done()` runs.
- If no valid calibration is saved at power-on, the SWR screen shows a banner, "NOT CALIBRATED — hold button to calibrate".

**Persistence:** use the existing config and calibration save slots. The last-used band is stored in the config.

**Delivery:**
- A repo, einsteine77/nanovna-swr (my proposal; private until Jer says otherwise), built in the cloud workspace with arm-none-eabi-gcc.
- The output files are `NanoVNA-SWR.H.bin` and a `.dfu`.
- A short Windows flashing guide: WinUSB through Zadig or STM32CubeProgrammer, then `dfu-util -d 0483:df11 -a 0 -s 0x08000000:leave -D NanoVNA-SWR.H.bin`.
- A stock NanoVNA-D v1.2.46 H .bin is included as a fallback.

## Left to the builder

- Exact pixel layout and fonts. The existing large font in NanoVNA-D is preferred so no new font data is needed.
- How to draw the front-panel graphic within the flash budget: vector rectangles and lines, not a bitmap.
- Which trace formats can be removed without touching the measurement code.
- The flash budget has to be checked after the trims and before the UI work starts. If it doesn't fit, trim further, starting with the Smith chart and polar formats.

## Calls Claude made (for Jer to check)

- One wide 1–450 MHz calibration that the band presets interpolate from.
- The 1.5 and 2.0 SWR colour thresholds.
- The band preset list.
- The full VNA menu is kept behind a long press, not removed.
- The USB shell is kept.
- The repo name, and keeping it private for now.
