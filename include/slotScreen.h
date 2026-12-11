#pragma once
#include <lvgl.h>
#include <stdint.h>

// "Lucky Block" free-play slot machine.
// Players win points only. Points have no cash value and cannot be bought or
// converted to sats. Spins come from a daily free allowance and from the
// miner's own accepted shares and best difficulty (see DESIGN.md §12).

#define SLOT_REEL_COUNT 3
#define SLOT_FREE_SPINS_PER_DAY 5
#define SLOT_SHARES_PER_BONUS_SPIN 500
#define SLOT_BEST_DIFF_BONUS_SPINS 3
#define SLOT_MAX_BONUS_SPINS 99

typedef enum {
    SLOT_SYMBOL_HASH = 0,  // "#"
    SLOT_SYMBOL_BAR,       // "BAR"
    SLOT_SYMBOL_BITCOIN,   // Bitcoin "B" with bars
    SLOT_SYMBOL_SEVEN,     // "7"
    SLOT_SYMBOL_COUNT
} slotSymbol_t;

extern lv_obj_t* slotsMainContainer;
extern lv_timer_t* slotSpinTimer;

// Builds the slot screen inside slotsMainContainer and starts the 1 s
// bookkeeping timer (daily reset, share bonus, lever).
extern void slotScreen();

// Starts a spin if the player has a spin. Returns false if not.
extern bool slotStartSpin();

// Points won for a stopped set of reels (0 = no win).
extern uint32_t slotPayout(const uint8_t reels[SLOT_REEL_COUNT]);

// Parses an esp-miner difficulty string such as "48.2M" or "1.05G".
extern double slotParseDifficulty(const char* text);

// Shows a stopped result without spinning (used by the simulator).
extern void slotShowResult(const uint8_t reels[SLOT_REEL_COUNT]);

// Hardware hooks, in slotHardware.cpp (stubbed in the simulator).
extern void slotLeverInit();
extern bool slotLeverPulled();  // true once per debounced pull
extern uint32_t slotRandom(uint32_t upperBound);
