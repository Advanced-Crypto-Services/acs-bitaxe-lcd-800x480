#pragma once
#include <ctime>

struct FixtureTime {
    bool fixed = false;  // false: follow the host clock
    int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
};

// Loads a fixture JSON file into IncomingData, MEMPOOL_STATE, the WiFi shim,
// special flags and NVS. Missing keys keep their current values, so a
// fixture can "extend" another one (see the "extends" key).
bool fixture_load(const char* path, FixtureTime* timeOut);

// Optional "slots": {"result": [a, b, c]} shows a stopped slot result
// (symbol ids from slotSymbol_t) so a screenshot can show a win.
extern bool simSlotHaveResult;
extern int simSlotResult[3];
