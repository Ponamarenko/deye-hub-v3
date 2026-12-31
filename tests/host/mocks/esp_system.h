#pragma once

#include <cstdint>

#ifdef __cplusplus
extern "C" {
#endif

uint32_t esp_random(void);
int64_t esp_timer_get_time(void);

#ifdef __cplusplus
}
#endif
