// Clock.h includes "Time.h". On case-insensitive file systems (macOS) this file
// also shadows <time.h>, so forward to the system header first.
#include_next <time.h>
