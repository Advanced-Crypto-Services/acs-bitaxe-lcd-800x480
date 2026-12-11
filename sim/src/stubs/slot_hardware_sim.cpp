// Replaces main/slotHardware.cpp: no lever, and a seeded host RNG so a
// screenshot run is repeatable.
#include "slotScreen.h"
#include <stdlib.h>

void slotLeverInit() {}
bool slotLeverPulled()
{
    return false;
}
uint32_t slotRandom(uint32_t upperBound)
{
    return upperBound ? (uint32_t)rand() % upperBound : 0;
}
