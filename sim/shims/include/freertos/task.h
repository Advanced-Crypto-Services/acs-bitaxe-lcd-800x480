#pragma once
#include "FreeRTOS.h"
typedef void* TaskHandle_t;
#ifdef __cplusplus
extern "C" {
#endif
void vTaskDelay(TickType_t ticks);
TickType_t xTaskGetTickCount(void);
#ifdef __cplusplus
}
#endif
