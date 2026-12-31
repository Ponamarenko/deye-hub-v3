#pragma once

#include <cstdint>

#ifdef __cplusplus
extern "C" {
#endif

typedef void* SemaphoreHandle_t;
typedef int BaseType_t;
typedef uint32_t TickType_t;

#define portMAX_DELAY 0xFFFFFFFFu
#define pdTRUE 1
#define pdFALSE 0

SemaphoreHandle_t xSemaphoreCreateMutex(void);
BaseType_t xSemaphoreTake(SemaphoreHandle_t, TickType_t);
BaseType_t xSemaphoreGive(SemaphoreHandle_t);
void vSemaphoreDelete(SemaphoreHandle_t);

#define pdMS_TO_TICKS(ms) (ms)

#ifdef __cplusplus
}
#endif
