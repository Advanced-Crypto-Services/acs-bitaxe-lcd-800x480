#pragma once
#include <stdint.h>
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
void sim_clock_set_virtual(bool on);
bool sim_clock_is_virtual(void);
void sim_clock_advance(uint32_t ms);
#ifdef __cplusplus
}
#endif
