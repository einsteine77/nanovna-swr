# NanoVNA SWR Mode Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build firmware for the F072 NanoVNA-H, based on NanoVNA-D. It boots into a large SWR screen with band presets and a guided OPEN/SHORT/LOAD calibration wizard.

**Architecture:** Fork DiSlord/NanoVNA-D at master (794c04b). The measurement and calibration code stays as it is. A `NANOVNA_SWR` build flag compiles out the extras. The pure logic (bands, SWR classing, minimum search, wizard state machine) lives in `swr_logic.c`, which is host-testable with gcc. The screen code lives in `vna_modules/swr_mode.c` and is `#include`d into `ui.c`, following the existing `vna_browser.c` pattern. That gives it access to ui.c's static helpers.

**Tech Stack:** C (ChibiOS/RT 3, STM32F072), arm-none-eabi-gcc 13.2, host gcc for unit tests, dfu-util for flashing.

**Spec:** `docs/superpowers/specs/2026-12-10-nanovna-swr-mode-design.md`

## Global Constraints

- Target: `TARGET=F072`, board NanoVNA-H, 320×240 LCD, touch plus a 3-way jog switch.
- Program flash region is 96 KB (`flash0`, 98,304 bytes). Stock build is 94,748 bytes (measured 2026-12-10), so 3,556 bytes are free. After trims, `H.bin` must be ≤ 90,000 bytes before the UI work and ≤ 97,000 bytes at the end.
- Keep: USB serial shell, `__DFU_SOFTWARE_MODE__`, `__USE_RTC__`, `__USE_BACKUP__`, all calibration and measurement code.
- Calibration span for the wizard: 1,000,000 Hz to 450,000,000 Hz, 101 points, saved to slot 0.
- SWR colours: < 1.5 green, 1.5–2.0 amber, > 2.0 red.
- Bands (Hz, 101 points each): 160 m 1.8M–2.0M; 80 m 3.5M–4.0M; 60 m 5.33M–5.41M; 40 m 7.0M–7.3M; 30 m 10.1M–10.15M; 20 m 14.0M–14.35M; 17 m 18.068M–18.168M; 15 m 21.0M–21.45M; 12 m 24.89M–24.99M; 10 m 28.0M–29.7M; 6 m 50M–54M; 2 m 144M–148M; 1.25 m 222M–225M; 70 cm 420M–450M; Custom.
- Wizard text, exactly: "Connect OPEN to CH0 (left port)", "Connect SHORT to CH0 (left port)", "Connect 50 ohm LOAD to CH0 (left port)", "Measuring...", "Calibration saved".
- No-calibration banner, exactly: "NOT CALIBRATED - hold button to calibrate".
- All on-screen text is spell-checked.

## Review Focus

1. **Cancel after OPEN or SHORT has been collected.** The previous calibration must come back unchanged. Owner: Task 2 (state machine test `cancel_after_open_restores`) and Task 4 (calls `caldata_recall(0)` on cancel).
2. **First boot after flashing, with no valid slot 0 calibration** (the old 0.4.0 data has a different magic number). The SWR screen shows the banner instead of garbage SWR numbers. Owner: Task 3.
3. **SWR is infinite or NaN** (open port, |Γ| ≥ 1). The display shows ">99" in red, nothing crashes, and the minimum search skips the point. Owner: Task 2 (`swr_class_inf`, `min_skips_nan`).
4. **A Custom range outside the 1–450 MHz calibrated span.** The screen shows "OUTSIDE CAL RANGE" in amber. Owner: Task 2 (`band_in_cal_range`) and Task 3.
5. **Jogging the marker past either band edge.** The marker stays at the edge and doesn't wrap. Owner: Task 2 (`marker_clamp`).

---

### Task 1: Fork, trims, flash budget

**Files:**
- Create: repo `einsteine77/nanovna-swr` (private), seeded from NanoVNA-D master 794c04b with submodules.
- Modify: `nanovna.h:36-115`. Wrap the following `#define`s in `#ifndef NANOVNA_SWR`: `__VNA_MEASURE_MODULE__` and its submodules, `__USE_SD_CARD__` and its submodules, `__REMOTE_DESKTOP__`, `__CAPTURE_RLE8__`, `__USE_SMOOTH__`, `__DIGIT_SEPARATOR__`, `__USE_GRID_VALUES__`.
- Modify: `Makefile`. Add `-DNANOVNA_SWR` to `UDEFS` when `TARGET=F072`.

- [ ] **Step 1:** Run `TARGET=F072 make` on the unmodified fork. Expected: `build/H.bin` is 94,748 bytes.
- [ ] **Step 2:** Apply the trims and rebuild. Expected: no warnings from trimmed-out references, and `H.bin` ≤ 90,000 bytes. If it's still over, also remove the Smith and polar trace formats from `trace_info_list` under `NANOVNA_SWR` and re-measure.
- [ ] **Step 3:** Record the size in `docs/flash-budget.md`. Commit: `build: SWR trim profile for F072`.

### Task 2: swr_logic, host-tested

**Files:**
- Create: `swr_logic.h`, `swr_logic.c` (no ChibiOS includes; `<stdint.h>`, `<math.h>` only)
- Create: `tests/test_swr_logic.c`, `tests/Makefile` (`make -C tests` builds with host gcc and runs)
- Modify: `Makefile` CSRC, adding `swr_logic.c`

**Interfaces (produces):**
- `typedef struct { const char *name; uint32_t start, stop; } swr_band_t;`
- `extern const swr_band_t swr_bands[]; #define SWR_BAND_COUNT 15` (index 14 = "Custom", with start/stop 0)
- `typedef enum { SWR_GOOD, SWR_FAIR, SWR_BAD } swr_class_t; swr_class_t swr_classify(float swr);`
- `float swr_from_gamma(float re, float im);` (returns `INFINITY` when |Γ| ≥ 1)
- `int swr_min_index(const float *swr, int n);` (skips non-finite values; returns -1 if none are finite)
- `int swr_marker_clamp(int idx, int delta, int n);`
- `int swr_band_in_cal_range(uint32_t start, uint32_t stop);` (cal range is 1,000,000–450,000,000)
- Wizard: `typedef enum { WZ_IDLE, WZ_OPEN, WZ_SHORT, WZ_LOAD, WZ_DONE } wz_state_t;` `typedef enum { WZ_EV_START, WZ_EV_NEXT, WZ_EV_MEASURED, WZ_EV_CANCEL } wz_event_t;` `typedef enum { WZ_ACT_NONE, WZ_ACT_SET_CAL_SWEEP, WZ_ACT_COLLECT_OPEN, WZ_ACT_COLLECT_SHORT, WZ_ACT_COLLECT_LOAD, WZ_ACT_FINISH, WZ_ACT_RESTORE } wz_action_t;` `wz_action_t wz_step(wz_state_t *s, wz_event_t ev);`

- [ ] **Step 1: Write the failing tests** in `tests/test_swr_logic.c`, plain asserts with a pass counter:
  - `swr_bands[0]` is `{"160m",1800000,2000000}`, `swr_bands[13]` is `{"70cm",420000000,450000000}`, `swr_bands[14].name` is `"Custom"`.
  - `swr_classify(1.49f)==SWR_GOOD`, `swr_classify(1.5f)==SWR_FAIR`, `swr_classify(2.0f)==SWR_FAIR`, `swr_classify(2.01f)==SWR_BAD`, `swr_classify(INFINITY)==SWR_BAD` (swr_class_inf).
  - `swr_from_gamma(0,0)==1.0f`; `fabsf(swr_from_gamma(0.2f,0)-1.5f)<1e-5`; `isinf(swr_from_gamma(1,0))`.
  - `swr_min_index({3,NAN,1.2,INFINITY,2},5)==2` (min_skips_nan); all non-finite gives `-1`.
  - `swr_marker_clamp(0,-1,101)==0`, `swr_marker_clamp(100,+1,101)==100`, `swr_marker_clamp(50,+3,101)==53` (marker_clamp).
  - `swr_band_in_cal_range(144000000,148000000)==1`, `(500000,2000000)==0`, `(420000000,460000000)==0` (band_in_cal_range).
  - Wizard happy path: from IDLE, START gives SET_CAL_SWEEP/OPEN; NEXT gives COLLECT_OPEN; MEASURED gives NONE/SHORT; NEXT gives COLLECT_SHORT; MEASURED gives NONE/LOAD; NEXT gives COLLECT_LOAD; MEASURED gives FINISH/DONE; NEXT gives NONE/IDLE.
  - `cancel_after_open_restores`: START, NEXT, MEASURED (now SHORT), then CANCEL gives RESTORE/IDLE. CANCEL from OPEN before any collect also gives RESTORE/IDLE. NEXT in IDLE gives NONE.
- [ ] **Step 2:** `make -C tests`. Expected: link errors (functions not defined).
- [ ] **Step 3:** Implement `swr_logic.c` to those signatures. SWR = (1+|Γ|)/(1−|Γ|).
- [ ] **Step 4:** `make -C tests`. Expected: `ALL PASS`. Also run `TARGET=F072 make`, which must build cleanly.
- [ ] **Step 5:** Commit: `feat: host-tested SWR logic and calibration wizard state machine`.

### Task 3: UI_SWR screen (default after boot)

**Files:**
- Create: `vna_modules/swr_mode.c` (included from `ui.c` right after the `vna_browser.c` include, under `#ifdef NANOVNA_SWR`)
- Modify: `ui.c`. Add `UI_SWR` to the mode enum (`ui.c:72`) and `[UI_SWR] = {ui_swr_lever, ui_swr_touch}` to `ui_handler[]` (`ui.c:3707`). At the end of UI init, call `ui_mode_swr()` when `NANOVNA_SWR` is set.
- Modify: `nanovna.h`. Add `uint8_t _swr_band;` to `config_t` under `NANOVNA_SWR`.

**Interfaces:**
- Consumes: everything from Task 2; NanoVNA-D's `set_sweep_frequency(ST_START/ST_STOP, f)`, `set_sweep_points(101)`, `measured[0][i]` (S11 re/im), `cal_status`, `config._swr_band`, `config_save()`.
- Produces: `void ui_mode_swr(void);` `static void ui_swr_lever(uint16_t status);` `static void ui_swr_touch(int x, int y);` `static void swr_redraw(void);` `static void swr_apply_band(int idx);` `static void ui_swr_long_menu(void);` (menu entries Calibrate / Full VNA menu / Back; Full VNA leaves through `ui_mode_normal()`, and a long press in normal mode returns to `ui_mode_swr()`)

- [ ] **Step 1:** Implement the screen to the spec layout: band name and marker frequency on top, large SWR value in the swr_classify colour (">99" when not finite), trace below with 1.5 and 2.0 lines, minimum marker from `swr_min_index`, band-edge labels. Show the exact banner text when `!(cal_status & CALSTAT_APPLY)`, and "OUTSIDE CAL RANGE" in amber when `!swr_band_in_cal_range(start,stop)`. Redraw after each completed sweep.
- [ ] **Step 2:** Input. Jog left/right calls `swr_marker_clamp`. Jog press opens the band list (keypad entry of start and stop for Custom). Long press opens `ui_swr_long_menu`. Touching the trace moves the marker; touching the band name opens the band list. Choosing a band calls `swr_apply_band`, which sets the sweep and does `config._swr_band=idx; config_save();`.
- [ ] **Step 3:** `TARGET=F072 make`. Expected: clean build, `H.bin` ≤ 97,000 bytes. `make -C tests` still passes.
- [ ] **Step 4:** Commit: `feat: SWR main screen with band presets`.

### Task 4: Calibration wizard screens

**Files:**
- Modify: `vna_modules/swr_mode.c` (adds `UI_SWR` sub-state `wz_state_t wz`)

**Interfaces:**
- Consumes: `wz_step`, `cal_collect(CAL_OPEN|CAL_SHORT|CAL_LOAD)`, `cal_done()`, `caldata_save(0)`, `caldata_recall(0)`, `swr_apply_band(config._swr_band)`.
- Produces: `static void swr_wizard_start(void);` `static void swr_wizard_draw(void);`

- [ ] **Step 1:** Map actions to calls. SET_CAL_SWEEP sets 1 MHz–450 MHz, 101 points, and clears `CALSTAT_APPLY`. COLLECT_* shows "Measuring...", calls `cal_collect`, then feeds MEASURED. FINISH calls `cal_done(); caldata_save(0);`, shows "Calibration saved" for 1.5 s, then `swr_apply_band(config._swr_band)`. RESTORE calls `caldata_recall(0)` if slot 0 is valid, otherwise clears the calibration, then `swr_apply_band(...)`.
- [ ] **Step 2:** Draw: an outline of the NanoVNA-H front from rectangles, CH0 on the left and CH1 on the right, both labelled, and a large arrow to CH0. Show the step text exactly as in Global Constraints, a step counter "Step N of 3", and on-screen NEXT and CANCEL touch buttons. Jog press = NEXT; long press = CANCEL.
- [ ] **Step 3:** `TARGET=F072 make` and `make -C tests`. Expected: both clean, `H.bin` ≤ 97,000 bytes.
- [ ] **Step 4:** Commit: `feat: guided OPEN/SHORT/LOAD calibration wizard`.

### Task 5: Release package and hardware check

**Files:**
- Create: `docs/FLASHING.md` (Windows: Zadig WinUSB on "STM32 BOOTLOADER", then `dfu-util -d 0483:df11 -a 0 -s 0x08000000:leave -D NanoVNA-SWR.H.bin`; how to enter DFU from 0.4.0 through CONFIG → DFU, or by holding the jog switch while powering on; fallback to the stock image)
- Create: `release/NanoVNA-SWR.H.bin`, `release/NanoVNA-SWR.H.dfu`, `release/NanoVNA-D.H.v1.2.46.bin` (stock fallback, SHA256 checked against the DiSlord release)

- [ ] **Step 1:** Build the release, write SHA256SUMS, and spell-check FLASHING.md and every UI string.
- [ ] **Step 2:** Push to private `einsteine77/nanovna-swr` and deliver the files to Jer.
- [ ] **Step 3 (needs Jer's go-ahead):** Jer flashes the unit. Check on the hardware: the banner shows on first boot; the wizard completes; a 50 Ω load reads SWR ≤ 1.05 across all bands; open and short read ">99"; cancel mid-wizard keeps the old calibration; the band survives a power cycle.
