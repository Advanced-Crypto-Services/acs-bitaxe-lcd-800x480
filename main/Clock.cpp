#include "Clock.h"
#include "NVS.h"

int32_t timeOffsetHours = 0;
int32_t timeOffsetMinutes = 0;
char offsetHoursStr[10];
char offsetMinutesStr[10];

void espTime()
{
    // Apply the time zone first, so local time is right even without WiFi.
    loadTimeZone();

    if (WiFi.status() != WL_CONNECTED) {
        Serial0.println("WiFi not connected - SNTP sync not possible");
        return;
    }
    // Initialize SNTP
    Serial0.println("Initializing SNTP");
    
    sntp_setoperatingmode(SNTP_OPMODE_POLL);
    sntp_setservername(0, "pool.ntp.org");
    sntp_set_sync_interval(3600000);  // Sync every hour
    sntp_init();

    // Wait for time to be set
    time_t now = 0;
    struct tm timeinfo = { 0 };
    int retry = 0;
    const int retry_count = 10;
    
    while (timeinfo.tm_year < (2016 - 1900) && ++retry < retry_count) {
        Serial0.println("Waiting for SNTP sync...");
        delay(1000);
        time(&now);
        localtime_r(&now, &timeinfo);
        Serial0.printf("Year: %d\n", timeinfo.tm_year);
    }

    char strftime_buf[64];
    localtime_r(&now, &timeinfo);
    strftime(strftime_buf, sizeof(strftime_buf), "%c", &timeinfo);
    Serial0.printf("Local date/time: %s\n", strftime_buf);
    IncomingData.status.clockSync = now;
}

uint32_t keepClockTime() 
{
    time_t now;
    struct tm timeinfo;
    char strftime_buf[64];
    
    // Get current time from ESP's internal time keeping
    time(&now);
    localtime_r(&now, &timeinfo);
    
    // Set TimeLib time using individual components
    setTime(timeinfo.tm_hour,
            timeinfo.tm_min,
            timeinfo.tm_sec,
            timeinfo.tm_mday,
            timeinfo.tm_mon + 1,    // tm_mon is 0-11, TimeLib expects 1-12
            timeinfo.tm_year + 1900); // tm_year is years since 1900
    
    // For debugging
    strftime(strftime_buf, sizeof(strftime_buf), "%c", &timeinfo);
    Serial0.printf("Local time: %s\n", strftime_buf);
    
    return now;
}

// US rules: second Sunday in March to first Sunday in November.
// EU rules: last Sunday in March to last Sunday in October, at 01:00 UTC.
// Australian rules: first Sunday in October to first Sunday in April.
const TimeZoneOption timeZoneOptions[] = {
    { "US Eastern", "EST5EDT,M3.2.0,M11.1.0" },
    { "US Central", "CST6CDT,M3.2.0,M11.1.0" },
    { "US Mountain", "MST7MDT,M3.2.0,M11.1.0" },
    { "Arizona", "MST7" },
    { "US Pacific", "PST8PDT,M3.2.0,M11.1.0" },
    { "Alaska", "AKST9AKDT,M3.2.0,M11.1.0" },
    { "Hawaii", "HST10" },
    { "UTC", "UTC0" },
    { "London", "GMT0BST,M3.5.0/1,M10.5.0" },
    { "Central Europe", "CET-1CEST,M3.5.0,M10.5.0/3" },
    { "Perth", "AWST-8" },
    { "Darwin", "ACST-9:30" },
    { "Adelaide", "ACST-9:30ACDT,M10.1.0,M4.1.0/3" },
    { "Brisbane", "AEST-10" },
    { "Sydney", "AEST-10AEDT,M10.1.0,M4.1.0/3" },
};
const size_t timeZoneOptionCount = sizeof(timeZoneOptions) / sizeof(timeZoneOptions[0]);

static const char* const DEFAULT_TIME_ZONE = "CST6CDT,M3.2.0,M11.1.0";  // US Central

static char currentTimeZone[64];

static void applyTimeZone(const char* posixTz)
{
    snprintf(currentTimeZone, sizeof(currentTimeZone), "%s", posixTz);
    setenv("TZ", currentTimeZone, 1);
    tzset();
    Serial0.printf("Time zone: %s\n", currentTimeZone);
}

void setTimeZone(const char* posixTz)
{
    if (posixTz == nullptr || posixTz[0] == '\0') {
        return;
    }
    applyTimeZone(posixTz);
    saveSettingsToNVSasString(NVS_KEY_TIME_ZONE, currentTimeZone, sizeof(currentTimeZone));
}

// Build a fixed-offset POSIX rule. POSIX signs are the reverse of UTC
// offsets: UTC-6 local time is written "UTC6".
static void fixedOffsetTimeZone(int32_t offsetHours, int32_t offsetMinutes, char* out, size_t size)
{
    // The sign comes from the hours, or from the minutes when hours is 0.
    const bool negative = (offsetHours < 0) || (offsetHours == 0 && offsetMinutes < 0);
    const int32_t totalMinutes = (negative ? -1 : 1) * ((abs(offsetHours) * 60) + abs(offsetMinutes));
    const char sign = (totalMinutes > 0) ? '-' : '+';
    const int32_t absMinutes = abs(totalMinutes);

    if (absMinutes % 60 == 0) {
        snprintf(out, size, "UTC%c%ld", sign, (long)(absMinutes / 60));
    } else {
        snprintf(out, size, "UTC%c%ld:%02ld", sign, (long)(absMinutes / 60), (long)(absMinutes % 60));
    }
}

// Custom offset from Settings. It has no daylight saving rule.
void setTimeOffset(int32_t offsetHours, int32_t offsetMinutes)
{
    timeOffsetHours = offsetHours;
    timeOffsetMinutes = offsetMinutes;

    char tz[32];
    fixedOffsetTimeZone(offsetHours, offsetMinutes, tz, sizeof(tz));
    setTimeZone(tz);
}

// Firmware up to v0.3.2 saved only a fixed offset (timeOffsetH/M).
// Map the old presets to the zone that shows the same time today
// (standard time in the northern winter), now with its DST rule.
// Offsets that match more than one zone stay fixed.
static const char* migrateOldOffset(int32_t hours, int32_t minutes)
{
    if (minutes == 0) {
        switch (hours) {
            case -5:
                return "EST5EDT,M3.2.0,M11.1.0";  // old "EST -5" and the old first-boot default
            case -6:
                return "CST6CDT,M3.2.0,M11.1.0";  // "CST -6"
            case -8:
                return "PST8PDT,M3.2.0,M11.1.0";  // "PST -8"
            case -9:
                return "AKST9AKDT,M3.2.0,M11.1.0";  // "AKST -9"
            case 1:
                return "CET-1CEST,M3.5.0,M10.5.0/3";  // "CET +1"
            case 11:
                return "AEST-10AEDT,M10.1.0,M4.1.0/3";  // "AEDT +11"
            default:
                break;
        }
    } else if (hours == 10 && minutes == 30) {
        return "ACST-9:30ACDT,M10.1.0,M4.1.0/3";  // "ACDT +10:30"
    }
    return nullptr;
}

void loadTimeZone()
{
    char saved[64];
    loadSettingsFromNVSasString(NVS_KEY_TIME_ZONE, saved, sizeof(saved));
    if (saved[0] != '\0') {
        applyTimeZone(saved);
        return;
    }

    loadSettingsFromNVSasString(NVS_KEY_TIME_OFFSET_HOURS, offsetHoursStr, sizeof(offsetHoursStr));
    loadSettingsFromNVSasString(NVS_KEY_TIME_OFFSET_MINUTES, offsetMinutesStr, sizeof(offsetMinutesStr));
    if (offsetHoursStr[0] == '\0' && offsetMinutesStr[0] == '\0') {
        setTimeZone(DEFAULT_TIME_ZONE);
        return;
    }

    timeOffsetHours = atoi(offsetHoursStr);
    timeOffsetMinutes = atoi(offsetMinutesStr);
    const char* migrated = migrateOldOffset(timeOffsetHours, timeOffsetMinutes);
    if (migrated != nullptr) {
        setTimeZone(migrated);
    } else {
        setTimeOffset(timeOffsetHours, timeOffsetMinutes);
    }
}

// New devices start on US Central with daylight saving.
void setFirstBootTime()
{
    setTimeZone(DEFAULT_TIME_ZONE);
}
