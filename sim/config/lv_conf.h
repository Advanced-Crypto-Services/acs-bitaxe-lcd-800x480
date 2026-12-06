// Simulator LVGL config: the device's include/lv_conf.h plus a few overrides.
// Keep display-affecting settings in the device file so the sim matches it.
#ifndef SIM_LV_CONF_H
#define SIM_LV_CONF_H
#include "../../include/lv_conf.h"

// The FPS/CPU overlay is not meaningful on a desktop and would pollute
// screenshots. Pass -DSIM_PERF_MONITOR=ON to CMake to show it anyway.
#ifndef SIM_PERF_MONITOR
#undef LV_USE_PERF_MONITOR
#define LV_USE_PERF_MONITOR 0
#endif

// The device asserts with while(1); on the host, abort so the crash is visible.
#undef LV_ASSERT_HANDLER_INCLUDE
#undef LV_ASSERT_HANDLER
#define LV_ASSERT_HANDLER_INCLUDE <stdlib.h>
#define LV_ASSERT_HANDLER abort();
#endif
