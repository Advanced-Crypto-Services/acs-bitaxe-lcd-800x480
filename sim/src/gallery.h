// Design-system gallery pages, rendered by the real LVGL build so the
// design reference is the device's own pixels. Simulator only.
#pragma once
#include <string>

// True if `name` is a gallery page ("tokens" or "type").
bool gallery_is_page(const std::string& name);

// Builds the page on a new screen and loads it. Every value comes from the
// live theme (getCurrentTheme()), so the page always matches the firmware.
void gallery_show(const std::string& name);
