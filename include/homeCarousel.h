#pragma once
#include <lvgl.h>

// Touch 2.0 home: a full-screen carousel. Tap the screen to go to the next view.
typedef enum {
    HOME_VIEW_TIME = 0,
    HOME_VIEW_PRICE,
    HOME_VIEW_NETWORK_HASHRATE,
    HOME_VIEW_BEST_DIFFICULTY,
    HOME_VIEW_DIFFICULTY,
    HOME_VIEW_HALVING,
    HOME_VIEW_COUNT
} homeView_t;

void homeCarousel(void);                 // Build the screen. Call once, with the LVGL lock held.
void homeCarouselShow(bool show);        // Show or hide the full-screen layer.
void homeCarouselSetView(homeView_t v);  // Go to one view and draw it now.
