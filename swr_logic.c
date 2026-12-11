/* SWR mode logic for NanoVNA-SWR (host-testable, no ChibiOS deps) */
#include <math.h>
#include "swr_logic.h"

const swr_band_t swr_bands[SWR_BAND_COUNT] = {
  {"160m",   1800000,   2000000},
  {"80m",    3500000,   4000000},
  {"60m",    5330000,   5410000},
  {"40m",    7000000,   7300000},
  {"30m",   10100000,  10150000},
  {"20m",   14000000,  14350000},
  {"17m",   18068000,  18168000},
  {"15m",   21000000,  21450000},
  {"12m",   24890000,  24990000},
  {"10m",   28000000,  29700000},
  {"6m",    50000000,  54000000},
  {"2m",   144000000, 148000000},
  {"1.25m",222000000, 225000000},
  {"70cm", 420000000, 450000000},
  {"Custom",        0,         0},
};

swr_class_t swr_classify(float swr) {
  if (!(swr < 1.5f)) {               /* NaN falls through to BAD */
    if (swr <= 2.0f) return SWR_FAIR;
    return SWR_BAD;
  }
  return SWR_GOOD;
}

float swr_from_gamma(float re, float im) {
  float g = sqrtf(re * re + im * im);
  if (!(g < 1.0f)) return INFINITY;
  return (1.0f + g) / (1.0f - g);
}

int swr_min_index(const float *swr, int n) {
  int best = -1;
  for (int i = 0; i < n; i++) {
    if (!isfinite(swr[i])) continue;
    if (best < 0 || swr[i] < swr[best]) best = i;
  }
  return best;
}

int swr_marker_clamp(int idx, int delta, int n) {
  int v = idx + delta;
  if (v < 0) v = 0;
  if (v > n - 1) v = n - 1;
  return v;
}

int swr_band_in_cal_range(uint32_t start, uint32_t stop) {
  return start >= SWR_CAL_START && stop <= SWR_CAL_STOP && start < stop;
}

wz_action_t wz_step(wz_state_t *s, wz_event_t ev) {
  if (ev == WZ_EV_CANCEL) {
    if (*s == WZ_IDLE) return WZ_ACT_NONE;
    *s = WZ_IDLE;
    return WZ_ACT_RESTORE;
  }
  switch (*s) {
  case WZ_IDLE:
    if (ev == WZ_EV_START) { *s = WZ_OPEN; return WZ_ACT_SET_CAL_SWEEP; }
    break;
  case WZ_OPEN:
    if (ev == WZ_EV_NEXT) return WZ_ACT_COLLECT_OPEN;
    if (ev == WZ_EV_MEASURED) { *s = WZ_SHORT; return WZ_ACT_NONE; }
    break;
  case WZ_SHORT:
    if (ev == WZ_EV_NEXT) return WZ_ACT_COLLECT_SHORT;
    if (ev == WZ_EV_MEASURED) { *s = WZ_LOAD; return WZ_ACT_NONE; }
    break;
  case WZ_LOAD:
    if (ev == WZ_EV_NEXT) return WZ_ACT_COLLECT_LOAD;
    if (ev == WZ_EV_MEASURED) { *s = WZ_DONE; return WZ_ACT_FINISH; }
    break;
  case WZ_DONE:
    if (ev == WZ_EV_NEXT) { *s = WZ_IDLE; return WZ_ACT_NONE; }
    break;
  }
  return WZ_ACT_NONE;
}

static const float swr_scales[SWR_SCALE_COUNT] = {2.0f, 3.0f, 5.0f, 10.0f};

float swr_scale_max(uint8_t idx) {
  return swr_scales[idx < SWR_SCALE_COUNT ? idx : SWR_SCALE_DEFAULT];
}

uint8_t swr_scale_next(uint8_t idx) {
  if (idx >= SWR_SCALE_COUNT) idx = SWR_SCALE_DEFAULT;
  return (idx + 1) % SWR_SCALE_COUNT;
}

int swr_plot_y(float swr, float ymax, int top, int height) {
  if (!(swr <= ymax)) swr = ymax;      /* NaN, inf and over-range pin to the top */
  if (swr < 1.0f) swr = 1.0f;
  return top + height - (int)((swr - 1.0f) * height / (ymax - 1.0f) + 0.5f);
}
