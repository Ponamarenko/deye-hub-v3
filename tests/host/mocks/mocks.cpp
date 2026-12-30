// Mock implementations of ESP-IDF functions used by session.cpp for host testing.

#include "esp_system.h"
#include "freertos/FreeRTOS.h"

// Controlled mock time (microseconds) — tests can advance it.
// Defined here so test binaries can access it via extern declaration.
int64_t g_mock_us = 0;

extern "C" int64_t esp_timer_get_time(void) {
    return g_mock_us;
}

extern "C" uint32_t esp_random(void) {
    static uint32_t seed = 0x12345678u;
    seed = seed * 1103515245u + 12345u;
    return seed;
}

// FreeRTOS semaphore mocks
extern "C" SemaphoreHandle_t xSemaphoreCreateMutex(void) {
    return reinterpret_cast<SemaphoreHandle_t>(0x1);
}
extern "C" BaseType_t xSemaphoreTake(SemaphoreHandle_t, TickType_t) {
    return pdTRUE;
}
extern "C" BaseType_t xSemaphoreGive(SemaphoreHandle_t) {
    return pdTRUE;
}
extern "C" void vSemaphoreDelete(SemaphoreHandle_t) {}
