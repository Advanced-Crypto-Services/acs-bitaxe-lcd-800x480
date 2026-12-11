#pragma once

#include <Arduino.h>
#include <time.h>  // was "Time.h", which only resolved on case-insensitive file systems
//#include "DateStrings.h"
#include "BAP.h"
#include "wifiFeatures.h"
#include "httpServer.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_sntp.h"

extern uint32_t keepClockTime();
extern void espTime();
extern int32_t timeOffsetHours;
extern int32_t timeOffsetMinutes;
extern char offsetHoursStr[10];
extern char offsetMinutesStr[10];
extern void setTimeOffset(int32_t offsetHours, int32_t offsetMinutes = 0);
extern void setFirstBootTime();

// A time zone the user can pick in Settings > Time.
// posixTz is a POSIX TZ rule. It holds the daylight saving rule, so the
// C library moves the clock on its own (see issue #27).
struct TimeZoneOption {
    const char* label;
    const char* posixTz;
};

extern const TimeZoneOption timeZoneOptions[];
extern const size_t timeZoneOptionCount;

// Apply a POSIX TZ rule and save it to NVS.
extern void setTimeZone(const char* posixTz);
// Load the saved time zone from NVS and apply it. Converts the old
// fixed-offset settings on first run after an update.
extern void loadTimeZone();