#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../swr_logic.h"

static int pass = 0, fail = 0;
#define CHECK(c) do { if (c) pass++; else { fail++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static void bands(void) {
  CHECK(SWR_BAND_COUNT == 15);
  CHECK(strcmp(swr_bands[0].name, "160m") == 0);
  CHECK(swr_bands[0].start == 1800000 && swr_bands[0].stop == 2000000);
  CHECK(strcmp(swr_bands[13].name, "70cm") == 0);
  CHECK(swr_bands[13].start == 420000000 && swr_bands[13].stop == 450000000);
  CHECK(strcmp(swr_bands[14].name, "Custom") == 0);
}

static void classify(void) {
  CHECK(swr_classify(1.49f) == SWR_GOOD);
  CHECK(swr_classify(1.5f) == SWR_FAIR);
  CHECK(swr_classify(2.0f) == SWR_FAIR);
  CHECK(swr_classify(2.01f) == SWR_BAD);
  CHECK(swr_classify(INFINITY) == SWR_BAD);   /* swr_class_inf */
  CHECK(swr_classify(NAN) == SWR_BAD);
}

static void gamma_to_swr(void) {
  CHECK(swr_from_gamma(0, 0) == 1.0f);
  CHECK(fabsf(swr_from_gamma(0.2f, 0) - 1.5f) < 1e-5f);
  CHECK(fabsf(swr_from_gamma(0, -0.2f) - 1.5f) < 1e-5f);
  CHECK(isinf(swr_from_gamma(1, 0)));
  CHECK(isinf(swr_from_gamma(0.9f, 0.9f)));
}

static void min_index(void) {   /* min_skips_nan */
  float a[] = {3, NAN, 1.2f, INFINITY, 2};
  CHECK(swr_min_index(a, 5) == 2);
  float b[] = {NAN, INFINITY};
  CHECK(swr_min_index(b, 2) == -1);
  CHECK(swr_min_index(a, 0) == -1);
}

static void marker(void) {      /* marker_clamp */
  CHECK(swr_marker_clamp(0, -1, 101) == 0);
  CHECK(swr_marker_clamp(100, 1, 101) == 100);
  CHECK(swr_marker_clamp(50, 3, 101) == 53);
  CHECK(swr_marker_clamp(2, -10, 101) == 0);
}

static void cal_range(void) {   /* band_in_cal_range */
  CHECK(swr_band_in_cal_range(144000000, 148000000) == 1);
  CHECK(swr_band_in_cal_range(500000, 2000000) == 0);
  CHECK(swr_band_in_cal_range(420000000, 460000000) == 0);
  CHECK(swr_band_in_cal_range(1000000, 450000000) == 1);
}

static void wizard_happy(void) {
  wz_state_t s = WZ_IDLE;
  CHECK(wz_step(&s, WZ_EV_START) == WZ_ACT_SET_CAL_SWEEP && s == WZ_OPEN);
  CHECK(wz_step(&s, WZ_EV_NEXT) == WZ_ACT_COLLECT_OPEN && s == WZ_OPEN);
  CHECK(wz_step(&s, WZ_EV_MEASURED) == WZ_ACT_NONE && s == WZ_SHORT);
  CHECK(wz_step(&s, WZ_EV_NEXT) == WZ_ACT_COLLECT_SHORT && s == WZ_SHORT);
  CHECK(wz_step(&s, WZ_EV_MEASURED) == WZ_ACT_NONE && s == WZ_LOAD);
  CHECK(wz_step(&s, WZ_EV_NEXT) == WZ_ACT_COLLECT_LOAD && s == WZ_LOAD);
  CHECK(wz_step(&s, WZ_EV_MEASURED) == WZ_ACT_FINISH && s == WZ_DONE);
  CHECK(wz_step(&s, WZ_EV_NEXT) == WZ_ACT_NONE && s == WZ_IDLE);
}

static void wizard_cancel(void) { /* cancel_after_open_restores */
  wz_state_t s = WZ_IDLE;
  wz_step(&s, WZ_EV_START); wz_step(&s, WZ_EV_NEXT); wz_step(&s, WZ_EV_MEASURED);
  CHECK(s == WZ_SHORT);
  CHECK(wz_step(&s, WZ_EV_CANCEL) == WZ_ACT_RESTORE && s == WZ_IDLE);
  s = WZ_IDLE; wz_step(&s, WZ_EV_START);
  CHECK(wz_step(&s, WZ_EV_CANCEL) == WZ_ACT_RESTORE && s == WZ_IDLE);
  s = WZ_IDLE;
  CHECK(wz_step(&s, WZ_EV_NEXT) == WZ_ACT_NONE && s == WZ_IDLE);
  CHECK(wz_step(&s, WZ_EV_CANCEL) == WZ_ACT_NONE && s == WZ_IDLE);
}

static void scale(void) {
  CHECK(SWR_SCALE_COUNT == 4);
  CHECK(swr_scale_max(0) == 2.0f && swr_scale_max(1) == 3.0f && swr_scale_max(2) == 5.0f && swr_scale_max(3) == 10.0f);
  CHECK(swr_scale_max(200) == 3.0f);            /* bad stored value -> default 3.0 */
  CHECK(swr_scale_next(1) == 2 && swr_scale_next(3) == 0 && swr_scale_next(200) == 2);
  /* plot mapping: SWR 1 at bottom, ymax at top, clipped, non-finite pinned to top */
  CHECK(swr_plot_y(1.0f, 3.0f, 86, 138) == 86 + 138);
  CHECK(swr_plot_y(3.0f, 3.0f, 86, 138) == 86);
  CHECK(swr_plot_y(2.0f, 3.0f, 86, 138) == 86 + 69);
  CHECK(swr_plot_y(7.0f, 3.0f, 86, 138) == 86);
  CHECK(swr_plot_y(INFINITY, 3.0f, 86, 138) == 86);
  CHECK(swr_plot_y(NAN, 3.0f, 86, 138) == 86);
  CHECK(swr_plot_y(0.5f, 3.0f, 86, 138) == 86 + 138);
}

int main(void) {
  scale();
  bands(); classify(); gamma_to_swr(); min_index(); marker(); cal_range();
  wizard_happy(); wizard_cancel();
  printf("%d passed, %d failed\n", pass, fail);
  if (fail) return 1;
  printf("ALL PASS\n");
  return 0;
}
