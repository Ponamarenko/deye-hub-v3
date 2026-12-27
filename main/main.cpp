#include <cinttypes>
#include <cstdio>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_system.h"

#include "deye_core/scheduler/scheduler.hpp"
#include "deye_core/store/store.hpp"
#include "deye_core/link/solarman_v5_link.hpp"
#include "deye_core/link/retry_policy.hpp"
#include "deye_core/link/transport_budget.hpp"

namespace {
constexpr const char* kTag = "deye_hub_v3";
constexpr const char* kVersion = "v3.0.0-dev.1";
}

extern "C" void app_main(void) {
    ESP_LOGI(kTag, "Deye Hub v3 test firmware");
    ESP_LOGI(kTag, "version=%s", kVersion);
    ESP_LOGI(kTag, "core: scheduler/store/link (Solarman V5 codec, read-only)");

    deye::Store store;
    deye::RetryPolicy retry_policy;
    deye::TransportBudget budget;
    deye::SolarmanV5Link link(&retry_policy, &budget, "test-device");
    deye::Scheduler scheduler;

    (void)store;
    (void)link;

    uint64_t now_ms = 0;
    uint32_t ticks = 0;
    for (;;) {
        scheduler.tick(now_ms);
        now_ms += 1000;
        ++ticks;
        if ((ticks % 30U) == 0U) {
            ESP_LOGI(kTag, "alive ticks=%" PRIu32 " scheduled=%zu",
                     ticks, scheduler.get_request_count());
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
