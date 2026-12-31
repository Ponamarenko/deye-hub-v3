// Mock implementations of ESP-IDF functions used by session.cpp for host testing.

#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include <cstddef>
#include <cstdint>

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

extern "C" void esp_fill_random(void *buf, size_t len) {
    uint8_t *p = static_cast<uint8_t *>(buf);
    for (size_t i = 0; i < len; ++i) {
        p[i] = static_cast<uint8_t>(esp_random() & 0xFF);
    }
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
