/* SWR mode logic for NanoVNA-SWR (host-testable, no ChibiOS deps) */
#pragma once
#include <stdint.h>

typedef struct { const char *name; uint32_t start, stop; } swr_band_t;
#define SWR_BAND_COUNT   15
#define SWR_BAND_CUSTOM  14
extern const swr_band_t swr_bands[SWR_BAND_COUNT];

#define SWR_CAL_START    1000000U
#define SWR_CAL_STOP     450000000U
#define SWR_CAL_POINTS   101

typedef enum { SWR_GOOD, SWR_FAIR, SWR_BAD } swr_class_t;
swr_class_t swr_classify(float swr);
float swr_from_gamma(float re, float im);
int   swr_min_index(const float *swr, int n);
int   swr_marker_clamp(int idx, int delta, int n);
int   swr_band_in_cal_range(uint32_t start, uint32_t stop);

typedef enum { WZ_IDLE, WZ_OPEN, WZ_SHORT, WZ_LOAD, WZ_DONE } wz_state_t;
typedef enum { WZ_EV_START, WZ_EV_NEXT, WZ_EV_MEASURED, WZ_EV_CANCEL } wz_event_t;
typedef enum { WZ_ACT_NONE, WZ_ACT_SET_CAL_SWEEP, WZ_ACT_COLLECT_OPEN, WZ_ACT_COLLECT_SHORT,
               WZ_ACT_COLLECT_LOAD, WZ_ACT_FINISH, WZ_ACT_RESTORE } wz_action_t;
wz_action_t wz_step(wz_state_t *s, wz_event_t ev);

/* Graph full-scale (top of the SWR axis), cycled by the user; index 1 (3.0) is the default */
#define SWR_SCALE_COUNT   4
#define SWR_SCALE_DEFAULT 1
float swr_scale_max(uint8_t idx);
uint8_t swr_scale_next(uint8_t idx);
int   swr_plot_y(float swr, float ymax, int top, int height);
