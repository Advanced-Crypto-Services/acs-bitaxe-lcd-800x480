// Hardware hooks for the slot machine screen: the optional lever and the RNG.
// The simulator replaces this file with sim/src/stubs/slot_hardware_sim.cpp.
#include "slotScreen.h"
#include <driver/gpio.h>
#include <esp_random.h>
#include <esp_timer.h>

// The lever closes a switch from the Waveshare Sensor header (GPIO6) to GND.
// The internal pull-up keeps the pin high when nothing is wired, so an empty
// header never triggers a spin.
#define SLOT_LEVER_GPIO GPIO_NUM_6
#define SLOT_LEVER_DEBOUNCE_US (30 * 1000)
#define SLOT_LEVER_REARM_US (500 * 1000)  // must be released this long before the next pull

static bool leverReady = false;

void slotLeverInit()
{
    gpio_config_t cfg = {};
    cfg.pin_bit_mask = 1ULL << SLOT_LEVER_GPIO;
    cfg.mode = GPIO_MODE_INPUT;
    cfg.pull_up_en = GPIO_PULLUP_ENABLE;
    cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
    cfg.intr_type = GPIO_INTR_DISABLE;
    leverReady = gpio_config(&cfg) == ESP_OK;
}

bool slotLeverPulled()
{
    if (!leverReady)
        return false;

    static int64_t releasedSince = 0;  // time the pin went high
    static int64_t pressedSince = 0;   // time the pin went low
    static bool armed = false;         // released long enough to accept a pull
    static bool fired = false;

    const int64_t now = esp_timer_get_time();
    const bool pressed = gpio_get_level(SLOT_LEVER_GPIO) == 0;

    if (!pressed) {
        pressedSince = 0;
        fired = false;
        if (releasedSince == 0)
            releasedSince = now;
        if (now - releasedSince >= SLOT_LEVER_REARM_US)
            armed = true;
        return false;
    }

    releasedSince = 0;
    if (pressedSince == 0)
        pressedSince = now;
    if (armed && !fired && now - pressedSince >= SLOT_LEVER_DEBOUNCE_US) {
        fired = true;
        armed = false;
        return true;
    }
    return false;
}

uint32_t slotRandom(uint32_t upperBound)
{
    if (upperBound == 0)
        return 0;
    // Rejection sampling avoids modulo bias.
    const uint32_t limit = UINT32_MAX - (UINT32_MAX % upperBound);
    uint32_t r;
    do {
        r = esp_random();
    } while (r >= limit);
    return r % upperBound;
}
