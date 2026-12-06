// Replaces main/lvgl_port_v8.cpp. The sim runs LVGL on one thread, so the
// port lock is a no-op.
#include "lvgl_port_v8.h"
bool lvgl_port_init(ESP_PanelLcd*, ESP_PanelTouch*) { return true; }
bool lvgl_port_lock(int) { return true; }
bool lvgl_port_unlock(void) { return true; }
