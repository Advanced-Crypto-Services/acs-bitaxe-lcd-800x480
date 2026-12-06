// Writes the visible LVGL object tree of the active screen and the top layer
// as JSON: geometry, styles, text, images, charts. Colours and fonts are named
// by their theme token when they match one. The Figma build reads this file.
// Simulator only.
#pragma once

// Returns false if the file cannot be written.
bool tree_dump(const char* path);
