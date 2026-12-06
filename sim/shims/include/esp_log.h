#pragma once
#include <stdio.h>
#include "esp_err.h"
#ifdef __cplusplus
extern "C" {
#endif
extern int sim_log_verbose;
#ifdef __cplusplus
}
#endif
#define SIM_LOG(lvl, tag, fmt, ...) do { if (sim_log_verbose || (lvl) == 'E' || (lvl) == 'W') fprintf(stderr, "%c (%s) " fmt "\n", lvl, tag, ##__VA_ARGS__); } while (0)
#define ESP_LOGE(tag, fmt, ...) SIM_LOG('E', tag, fmt, ##__VA_ARGS__)
#define ESP_LOGW(tag, fmt, ...) SIM_LOG('W', tag, fmt, ##__VA_ARGS__)
#define ESP_LOGI(tag, fmt, ...) SIM_LOG('I', tag, fmt, ##__VA_ARGS__)
#define ESP_LOGD(tag, fmt, ...) do {} while (0)
#define ESP_LOGV(tag, fmt, ...) do {} while (0)
