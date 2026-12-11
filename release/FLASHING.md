# Flashing NanoVNA-SWR on Windows

Firmware: `NanoVNA-SWR.H.bin`, version 1.2.52-SWR1.1 N2UGS, for the **NanoVNA-H (STM32F072) only**.
Fallback: `NanoVNA-D-stock-794c04b.H.bin` (stock DiSlord NanoVNA-D 1.2.52, built from the same source without the SWR changes).

The STM32 DFU bootloader is in ROM. A failed or interrupted flash can always be redone, so the unit can't be bricked this way.

## 1. Put the NanoVNA in DFU mode

On the current 0.4.0 firmware: **CONFIG → DFU → RESET AND ENTER DFU**. The screen goes blank or white, which is normal.
If that menu isn't there, power the unit off, hold the jog switch pressed in, and power it on.

## 2. One-time driver setup (Zadig)

1. Download Zadig from https://zadig.akeo.ie and run it.
2. **Options → List All Devices**, then pick **STM32 BOOTLOADER**.
3. Set the target driver to **WinUSB** and click **Install Driver** (or Replace Driver).

## 3a. Flash from Chrome or Edge (nothing to install)

1. Open https://devanlai.github.io/webdfu/dfu-util/
2. Click **Connect** and choose **STM32 BOOTLOADER**, then the interface **@Internal Flash /0x08000000/...**
3. Under Download, choose `NanoVNA-SWR.H.bin` and click **Download**.
4. When it finishes, power-cycle the NanoVNA.

## 3b. Or flash with dfu-util

```
dfu-util -d 0483:df11 -a 0 -s 0x08000000:leave -D NanoVNA-SWR.H.bin
```

## 4. First power-on

- It opens on the SWR screen with the red **NOT CALIBRATED** banner. This is expected, because the old calibration doesn't carry over.
- **Hold the button** → **Calibrate**. Then follow the screens: OPEN, SHORT, then the 50 ohm LOAD, each on **CH0 (left port)**. Press the button or tap NEXT after fitting each standard.
- One calibration (1 to 450 MHz) covers every band preset.
- **Touch out of line?** The touch calibration is reset by the new firmware. Hold the button → **Full VNA menu** → CONFIG → TOUCH CAL. Hold the button again to return to the SWR screen. The jog switch works without touch calibration.
- **Odd readings above 300 MHz?** Your unit may use an MS5351 chip. Set it under Full VNA menu → CONFIG → EXPERT SETTINGS → MORE → MODE.

## Controls

| On the SWR screen | Does |
|---|---|
| Turn the jog switch | Move the marker (the screen shows "marker" instead of "at lowest") |
| Press | Band list (160 m … 70 cm, Custom) |
| Hold (half a second) | Menu: Calibrate / Graph top / Full VNA menu / Back |
| Tap the scale numbers (right edge of the graph) | Change the graph top: 3.0 → 5.0 → 10 → 2.0 |
| Tap the graph (anywhere else) | Put the marker there |
| Tap the band name | Band list |

In the full VNA screen, hold the button to return to the SWR screen.

## Back to stock

Repeat step 3 with `NanoVNA-D-stock-794c04b.H.bin`.
