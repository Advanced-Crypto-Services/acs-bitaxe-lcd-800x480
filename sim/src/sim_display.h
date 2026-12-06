#pragma once
#include <stdint.h>

// Creates the LVGL display (and pointer input when a window is open).
// headless = true renders to memory only; no SDL needed.
bool sim_display_init(bool headless, int zoom);
// Pumps window events. Returns false when the user closed the window.
bool sim_display_poll(void);
// Writes the current frame buffer to a PNG file.
bool sim_display_save_png(const char* path);
// True once after the user pressed S in the window (screenshot request).
bool sim_display_take_screenshot_request(void);
void sim_display_shutdown(void);
