/*
 * NanoVNA-SWR: simple SWR screen and guided calibration wizard.
 * Included from ui.c (like vna_browser.c) so it can use ui.c static helpers.
 * Logic lives in swr_logic.c (host-tested); this file is screen + input only.
 */
#include "../swr_logic.h"

enum { SWR_VIEW_MAIN, SWR_VIEW_BANDS, SWR_VIEW_MENU, SWR_VIEW_WIZARD };

static uint8_t   swr_view;
static uint8_t   swr_home = 1;      // 1: leaving menus/keypad returns to SWR screen
static uint8_t   swr_custom_step;   // 1: waiting START entry, 2: waiting STOP entry
static int16_t   swr_marker = -1;   // -1: auto (follow lowest SWR)
static int8_t    swr_sel;           // highlighted item in band list / menu
static wz_state_t wz = WZ_IDLE;

#define SWR_GX      10
#define SWR_GW      300
#define SWR_GY      86
#define SWR_GH      138
#define SWR_SCALE_HIT_W 34    // tap the scale labels at the graph's right edge to change the top

static float swr_at(int i) {
  return swr_from_gamma(measured[0][i][0], measured[0][i][1]);
}

static int swr_band_index(void) {
  int b = config._swr_band;
  return b < SWR_BAND_COUNT ? b : 1;   // default 80m
}

static void swr_format(char *buf, int len, float v) {
  if (!isfinite(v) || v >= 99.5f) { plot_printf(buf, len, ">99"); return; }
  uint32_t c = (uint32_t)(v * 100.0f + 0.5f);
  plot_printf(buf, len, "%u.%02u", (unsigned)(c / 100), (unsigned)(c % 100));
}

static void swr_format_freq(char *buf, int len, freq_t f) {
  plot_printf(buf, len, "%u.%03u MHz", (unsigned)(f / 1000000), (unsigned)((f / 1000) % 1000));
}

static uint16_t swr_class_color(float v) {
  switch (swr_classify(v)) {
    case SWR_GOOD: return LCD_TRACE_3_COLOR;  // green
    case SWR_FAIR: return LCD_TRACE_1_COLOR;  // amber (palette yellow)
    default:       return LCD_TRACE_5_COLOR;  // red
  }
}

// config._swr_scale stores index+1 so a blank (0) config byte means the 3.0 default
static uint8_t swr_scale_idx(void) { return config._swr_scale ? config._swr_scale - 1 : SWR_SCALE_DEFAULT; }
static float swr_ymax(void) { return swr_scale_max(swr_scale_idx()); }

static int swr_y(float v) {
  return swr_plot_y(v, swr_ymax(), SWR_GY, SWR_GH);
}

static void swr_cycle_scale(void) {
  config._swr_scale = swr_scale_next(swr_scale_idx()) + 1;
  config_save();
}

// Reference line with its value label at the graph's right edge
static void swr_ref_line(float v, uint16_t color) {
  char buf[8];
  if (v > swr_ymax()) return;
  int y = swr_y(v);
  lcd_set_foreground(color);
  lcd_line(SWR_GX, y, SWR_GX + SWR_GW, y);
  uint32_t c = (uint32_t)(v * 10.0f + 0.5f);
  plot_printf(buf, sizeof buf, "%u.%u", (unsigned)(c / 10), (unsigned)(c % 10));
  lcd_drawstring(SWR_GX + SWR_GW - FONT_STR_WIDTH(strlen(buf)), y < SWR_GY + 12 ? y + 2 : y - 11, buf);
}

static void swr_apply_band(int idx) {
  if (idx < 0 || idx >= SWR_BAND_COUNT) idx = 1;
  bool changed = config._swr_band != idx;
  config._swr_band = idx;
  if (idx != SWR_BAND_CUSTOM) {
    set_sweep_points(SWR_CAL_POINTS);
    set_sweep_frequency(ST_START, swr_bands[idx].start);
    set_sweep_frequency(ST_STOP,  swr_bands[idx].stop);
  }
  swr_marker = -1;
  if (changed) config_save();
}

// ---------------------------------------------------------------- main screen
static void swr_draw_main(void) {
  char buf[24];
  int n = sweep_points;
  freq_t f0 = get_sweep_frequency(ST_START), f1 = get_sweep_frequency(ST_STOP);

  // lowest SWR point, skipping non-finite values (same rule as swr_min_index)
  int imin = -1; float vmin = 0;
  for (int i = 0; i < n; i++) {
    float v = swr_at(i);
    if (!isfinite(v)) continue;
    if (imin < 0 || v < vmin) { imin = i; vmin = v; }
  }
  int m = swr_marker >= 0 ? swr_marker : (imin >= 0 ? imin : n / 2);
  if (m >= n) m = n - 1;
  float vm = swr_at(m);

  lcd_set_colors(LCD_FG_COLOR, LCD_BG_COLOR);
  lcd_clear_screen();

  // Top line: band name + marker frequency
  int b = swr_band_index();
  lcd_drawstring_size(swr_bands[b].name, 4, 2, 2);
  swr_format_freq(buf, sizeof buf, getFrequency(m));
  lcd_drawstring_size(buf, LCD_WIDTH - 4 - FONT_STR_WIDTH(strlen(buf)) * 2, 2, 2);

  // Big SWR value
  lcd_drawstring_size("SWR", 4, 40, 2);
  swr_format(buf, sizeof buf, vm);
  lcd_set_foreground(swr_class_color(vm));
  lcd_drawstring_size(buf, 60, 28, 4);
  lcd_set_foreground(LCD_FG_COLOR);
  lcd_drawstring(220, 34, swr_marker < 0 ? "at lowest" : "marker");
  lcd_drawstring(220, 50, "hold: menu");
  lcd_drawstring(220, 64, "press: bands");

  // Graph frame and reference lines
  lcd_set_foreground(LCD_GRID_COLOR);
  lcd_line(SWR_GX, SWR_GY, SWR_GX, SWR_GY + SWR_GH);
  lcd_line(SWR_GX, SWR_GY + SWR_GH, SWR_GX + SWR_GW, SWR_GY + SWR_GH);
  // grid steps sized to the chosen top, then the 1.5 / 2.0 limit lines on top
  {
    float ymax = swr_ymax();
    float step = ymax <= 2.0f ? 0.25f : ymax <= 3.0f ? 0.5f : ymax <= 5.0f ? 1.0f : 2.0f;
    for (float v = 1.0f + step; v <= ymax + 0.001f; v += step)
      if (v != 1.5f && v != 2.0f) swr_ref_line(v, LCD_GRID_COLOR);
  }
  swr_ref_line(2.0f, LCD_TRACE_1_COLOR);
  swr_ref_line(1.5f, LCD_TRACE_3_COLOR);

  // Trace
  lcd_set_foreground(LCD_TRACE_2_COLOR);
  int px = SWR_GX, py = swr_y(swr_at(0));
  for (int i = 1; i < n; i++) {
    int x = SWR_GX + i * SWR_GW / (n - 1), y = swr_y(swr_at(i));
    lcd_line(px, py, x, y);
    px = x; py = y;
  }
  // Marker
  int mx = SWR_GX + m * SWR_GW / (n - 1);
  lcd_set_foreground(LCD_FG_COLOR);
  lcd_line(mx, SWR_GY, mx, SWR_GY + SWR_GH);

  // Band edge labels
  swr_format_freq(buf, sizeof buf, f0);
  lcd_drawstring(SWR_GX, SWR_GY + SWR_GH + 3, buf);
  swr_format_freq(buf, sizeof buf, f1);
  lcd_drawstring(SWR_GX + SWR_GW - FONT_STR_WIDTH(strlen(buf)), SWR_GY + SWR_GH + 3, buf);

  // Warnings
  if (!(cal_status & CALSTAT_APPLY)) {
    lcd_set_colors(LCD_BG_COLOR, LCD_TRACE_5_COLOR);
    lcd_printf(SWR_GX + 2, SWR_GY + 2, " NOT CALIBRATED - hold button to calibrate ");
  } else if (!swr_band_in_cal_range(f0, f1)) {
    lcd_set_colors(LCD_BG_COLOR, LCD_TRACE_1_COLOR);
    lcd_printf(SWR_GX + 2, SWR_GY + 2, " OUTSIDE CAL RANGE ");
  }
  lcd_set_colors(LCD_FG_COLOR, LCD_BG_COLOR);
}

// ---------------------------------------------------------- band list / menu
#define SWR_LIST_COLS 3
#define SWR_CELL_W    (LCD_WIDTH / SWR_LIST_COLS)
#define SWR_CELL_H    44
#define SWR_LIST_Y    20

static void swr_draw_cell(int x, int y, int w, int h, const char *txt, bool sel) {
  lcd_set_colors(LCD_MENU_TEXT_COLOR, sel ? LCD_MENU_ACTIVE_COLOR : LCD_MENU_COLOR);
  lcd_fill(x + 2, y + 2, w - 4, h - 4);
  if (sel) { lcd_set_foreground(LCD_TRACE_5_COLOR); lcd_line(x + 2, y + h - 4, x + w - 3, y + h - 4); lcd_set_foreground(LCD_MENU_TEXT_COLOR); }
  int tw = FONT_STR_WIDTH(strlen(txt)) * 2;
  lcd_drawstring_size(txt, x + (w - tw) / 2, y + (h - FONT_GET_HEIGHT * 2) / 2, 2);
}

static void swr_draw_bands(void) {
  lcd_set_colors(LCD_FG_COLOR, LCD_BG_COLOR);
  lcd_clear_screen();
  lcd_drawstring(4, 4, "Select band (turn = move, press = pick)");
  for (int i = 0; i < SWR_BAND_COUNT; i++)
    swr_draw_cell((i % SWR_LIST_COLS) * SWR_CELL_W, SWR_LIST_Y + (i / SWR_LIST_COLS) * SWR_CELL_H,
                  SWR_CELL_W, SWR_CELL_H, swr_bands[i].name, i == swr_sel);
  lcd_set_colors(LCD_FG_COLOR, LCD_BG_COLOR);
}

static const char * const swr_menu_items[] = {"Calibrate", NULL, "Full VNA menu", "Back"};
#define SWR_MENU_COUNT 4
#define SWR_MENU_Y     12
#define SWR_MENU_STEP  56

static void swr_draw_menu(void) {
  char buf[20];
  lcd_set_colors(LCD_FG_COLOR, LCD_BG_COLOR);
  lcd_clear_screen();
  for (int i = 0; i < SWR_MENU_COUNT; i++) {
    const char *t = swr_menu_items[i];
    if (!t) {
      uint32_t c = (uint32_t)(swr_ymax() * 10.0f + 0.5f);
      plot_printf(buf, sizeof buf, "Graph top: %u.%u", (unsigned)(c / 10), (unsigned)(c % 10));
      t = buf;
    }
    swr_draw_cell(40, SWR_MENU_Y + i * SWR_MENU_STEP, LCD_WIDTH - 80, SWR_MENU_STEP - 6, t, i == swr_sel);
  }
  lcd_set_colors(LCD_FG_COLOR, LCD_BG_COLOR);
}

// ------------------------------------------------------------------ wizard
static void swr_wizard_draw(const char *status) {
  static const char * const step_text[] = {
    [WZ_OPEN]  = "Connect OPEN to CH0 (left port)",
    [WZ_SHORT] = "Connect SHORT to CH0 (left port)",
    [WZ_LOAD]  = "Connect 50 ohm LOAD to CH0 (left port)",
  };
  char buf[24];
  lcd_set_colors(LCD_FG_COLOR, LCD_BG_COLOR);
  lcd_clear_screen();
  lcd_drawstring_size("CALIBRATION", 4, 2, 2);
  if (wz >= WZ_OPEN && wz <= WZ_LOAD) {
    plot_printf(buf, sizeof buf, "Step %d of 3", wz - WZ_OPEN + 1);
    lcd_drawstring(LCD_WIDTH - 4 - FONT_STR_WIDTH(strlen(buf)), 6, buf);
  }

  // Front edge of the NanoVNA-H: body, CH0 (left) and CH1 (right) SMA ports
  lcd_set_foreground(LCD_GRID_COLOR);
  lcd_line(40, 150, 280, 150); lcd_line(40, 150, 40, 200);
  lcd_line(280, 150, 280, 200); lcd_line(40, 200, 280, 200);
  lcd_set_colors(LCD_BG_COLOR, LCD_TRACE_1_COLOR);
  lcd_fill(70, 136, 24, 14);                       // CH0 connector
  lcd_set_colors(LCD_BG_COLOR, LCD_GRID_COLOR);
  lcd_fill(226, 136, 24, 14);                      // CH1 connector
  lcd_set_colors(LCD_FG_COLOR, LCD_BG_COLOR);
  lcd_drawstring(62, 206, "CH0 (S11)");
  lcd_drawstring(218, 206, "CH1 (S21)");
  lcd_drawstring(122, 170, "NanoVNA-H");

  if (wz >= WZ_OPEN && wz <= WZ_LOAD) {
    // Big arrow down onto CH0
    lcd_set_foreground(LCD_TRACE_1_COLOR);
    for (int d = -2; d <= 2; d++) lcd_line(82 + d, 96, 82 + d, 130);
    for (int k = 0; k < 10; k++) lcd_line(82 - 10 + k, 120 + k, 82 + 10 - k, 120 + k);
    lcd_set_foreground(LCD_FG_COLOR);
    lcd_drawstring_size(step_text[wz], 4, 34, 1);
    lcd_drawstring(4, 52, "then press the button or tap NEXT");
  }
  if (status) {
    lcd_set_foreground(LCD_TRACE_3_COLOR);
    lcd_drawstring_size(status, 4, 70, 2);
    lcd_set_foreground(LCD_FG_COLOR);
  }
  if (wz != WZ_DONE) {
    swr_draw_cell(200, 84, 110, 40, "NEXT", false);
    swr_draw_cell(200, 22 + 196, 110, 22, "CANCEL", false);
  }
  lcd_set_colors(LCD_FG_COLOR, LCD_BG_COLOR);
}

static void swr_wizard_event(wz_event_t ev);

static void swr_wizard_do(wz_action_t act) {
  switch (act) {
    case WZ_ACT_SET_CAL_SWEEP:
      set_sweep_points(SWR_CAL_POINTS);
      set_sweep_frequency(ST_START, SWR_CAL_START);
      set_sweep_frequency(ST_STOP,  SWR_CAL_STOP);
      cal_status = 0;                       // fresh calibration over the wide span
      swr_wizard_draw(NULL);
      break;
    case WZ_ACT_COLLECT_OPEN:
    case WZ_ACT_COLLECT_SHORT:
    case WZ_ACT_COLLECT_LOAD:
      swr_wizard_draw("Measuring...");
      cal_collect(act == WZ_ACT_COLLECT_OPEN ? CAL_OPEN : act == WZ_ACT_COLLECT_SHORT ? CAL_SHORT : CAL_LOAD);
      swr_wizard_event(WZ_EV_MEASURED);
      break;
    case WZ_ACT_FINISH:
      cal_done();
      caldata_save(0);
      swr_wizard_draw("Calibration saved");
      chThdSleepMilliseconds(1500);
      swr_wizard_event(WZ_EV_NEXT);         // DONE -> IDLE
      swr_apply_band(swr_band_index());
      swr_view = SWR_VIEW_MAIN;
      swr_draw_main();
      break;
    case WZ_ACT_RESTORE:
      if (caldata_recall(0) != 0) cal_status = 0;
      swr_apply_band(swr_band_index());
      swr_view = SWR_VIEW_MAIN;
      swr_draw_main();
      break;
    case WZ_ACT_NONE:
      if (wz >= WZ_OPEN && wz <= WZ_LOAD) swr_wizard_draw(NULL);
      break;
  }
}

static void swr_wizard_event(wz_event_t ev) {
  swr_wizard_do(wz_step(&wz, ev));
}

static void swr_wizard_start(void) {
  swr_view = SWR_VIEW_WIZARD;
  wz = WZ_IDLE;
  swr_wizard_event(WZ_EV_START);
}

// ------------------------------------------------------------- mode entry
static void swr_redraw(void) {
  switch (swr_view) {
    case SWR_VIEW_MAIN:   swr_draw_main();  break;
    case SWR_VIEW_BANDS:  swr_draw_bands(); break;
    case SWR_VIEW_MENU:   swr_draw_menu();  break;
    default: break;   // wizard draws itself on each step
  }
}

void ui_mode_swr(void) {
  swr_home = 1;
  swr_custom_step = 0;
  ui_mode = UI_SWR;
  set_area_size(0, 0);
  swr_view = SWR_VIEW_MAIN;
  swr_redraw();
}

void ui_swr_boot(void) {
  int b = swr_band_index();
  if (b != SWR_BAND_CUSTOM) swr_apply_band(b);
  ui_mode_swr();
}

bool ui_swr_active(void) { return ui_mode == UI_SWR; }

// Called from the sweep thread after each completed sweep
void ui_swr_sweep_done(void) {
  if (swr_view == SWR_VIEW_MAIN) swr_draw_main();
}

static void swr_leave_to_vna(void) {
  swr_home = 0;
  ui_mode = UI_NORMAL;
  set_area_size(AREA_WIDTH_NORMAL, AREA_HEIGHT_NORMAL);
  lcd_set_colors(LCD_FG_COLOR, LCD_BG_COLOR);
  lcd_clear_screen();
  request_to_redraw(REDRAW_ALL);
}

static void swr_pick_band(int idx) {
  if (idx == SWR_BAND_CUSTOM) {
    config._swr_band = SWR_BAND_CUSTOM;
    config_save();
    swr_custom_step = 1;
    ui_mode = UI_NORMAL;           // keypad returns through ui_mode_normal() hook
    ui_mode_keypad(KM_START);
    return;
  }
  swr_apply_band(idx);
  swr_view = SWR_VIEW_MAIN;
  swr_draw_main();
}

static void swr_menu_pick(int i) {
  if (i == 0) { swr_wizard_start(); return; }
  if (i == 1) { swr_cycle_scale(); swr_draw_menu(); return; }   // stay in menu to see the new value
  if (i == 2) { swr_leave_to_vna(); return; }
  swr_view = SWR_VIEW_MAIN;
  swr_draw_main();
}

// Hook: called first in ui_mode_normal(); returns true if it handled the switch
static bool swr_normal_hook(void) {
  if (!swr_home) return false;
  if (swr_custom_step == 1) {      // START entered, now ask STOP
    swr_custom_step = 2;
    ui_mode = UI_NORMAL;
    ui_mode_keypad(KM_STOP);
    return true;
  }
  swr_custom_step = 0;
  swr_marker = -1;
  ui_mode_swr();
  return true;
}

// --------------------------------------------------------------- input
static void ui_swr_lever(uint16_t status) {
  if (status & EVT_BUTTON_SINGLE_CLICK) {
    bool longp = btn_wait_release() == EVT_BUTTON_DOWN_LONG;
    switch (swr_view) {
      case SWR_VIEW_MAIN:
        swr_sel = longp ? 0 : swr_band_index();
        swr_view = longp ? SWR_VIEW_MENU : SWR_VIEW_BANDS;
        swr_redraw();
        break;
      case SWR_VIEW_BANDS: if (!longp) swr_pick_band(swr_sel); else { swr_view = SWR_VIEW_MAIN; swr_redraw(); } break;
      case SWR_VIEW_MENU:  if (!longp) swr_menu_pick(swr_sel); else { swr_view = SWR_VIEW_MAIN; swr_redraw(); } break;
      case SWR_VIEW_WIZARD: swr_wizard_event(longp ? WZ_EV_CANCEL : WZ_EV_NEXT); break;
    }
    if (longp) btn_wait_release();
    return;
  }
  int d = (status & EVT_UP) ? 1 : (status & EVT_DOWN) ? -1 : 0;
  if (!d) return;
  switch (swr_view) {
    case SWR_VIEW_MAIN: {
      int cur = swr_marker >= 0 ? swr_marker : sweep_points / 2;
      if (swr_marker < 0) {        // start from the auto (lowest) point
        float vmin = 0; int imin = -1;
        for (int i = 0; i < sweep_points; i++) { float v = swr_at(i); if (isfinite(v) && (imin < 0 || v < vmin)) { imin = i; vmin = v; } }
        if (imin >= 0) cur = imin;
      }
      swr_marker = swr_marker_clamp(cur, d, sweep_points);
      swr_draw_main();
      break;
    }
    case SWR_VIEW_BANDS:
      swr_sel = (swr_sel + d + SWR_BAND_COUNT) % SWR_BAND_COUNT;
      swr_draw_bands();
      break;
    case SWR_VIEW_MENU:
      swr_sel = (swr_sel + d + SWR_MENU_COUNT) % SWR_MENU_COUNT;
      swr_draw_menu();
      break;
    default: break;
  }
}

static void ui_swr_touch(int x, int y) {
  touch_wait_release();
  switch (swr_view) {
    case SWR_VIEW_MAIN:
      if (y < 24 && x < LCD_WIDTH / 2) { swr_sel = swr_band_index(); swr_view = SWR_VIEW_BANDS; swr_redraw(); }
      else if (y >= SWR_GY && y <= SWR_GY + SWR_GH && x > SWR_GX + SWR_GW - SWR_SCALE_HIT_W) {
        swr_cycle_scale();
        swr_draw_main();
      }
      else if (y >= SWR_GY && x >= SWR_GX && x <= SWR_GX + SWR_GW) {
        swr_marker = swr_marker_clamp(((x - SWR_GX) * (sweep_points - 1) + SWR_GW / 2) / SWR_GW, 0, sweep_points);
        swr_draw_main();
      }
      break;
    case SWR_VIEW_BANDS: {
      if (y < SWR_LIST_Y) break;
      int i = ((y - SWR_LIST_Y) / SWR_CELL_H) * SWR_LIST_COLS + x / SWR_CELL_W;
      if (i >= 0 && i < SWR_BAND_COUNT) swr_pick_band(i);
      break;
    }
    case SWR_VIEW_MENU: {
      int i = (y - SWR_MENU_Y) / SWR_MENU_STEP;
      if (x >= 40 && x < LCD_WIDTH - 40 && i >= 0 && i < SWR_MENU_COUNT) swr_menu_pick(i);
      break;
    }
    case SWR_VIEW_WIZARD:
      if (x >= 200 && y >= 84 && y < 124 && wz != WZ_DONE) swr_wizard_event(WZ_EV_NEXT);
      else if (x >= 200 && y >= 210) swr_wizard_event(WZ_EV_CANCEL);
      break;
  }
}
