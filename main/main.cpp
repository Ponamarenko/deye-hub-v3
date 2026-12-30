#include <cinttypes>
#include <cstdio>
#include <memory>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_app_desc.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_system.h"

#include "scheduler/scheduler.hpp"
#include "store/store.hpp"
#include "link/solarman_v5_link.hpp"
#include "link/retry_policy.hpp"
#include "link/transport_budget.hpp"
#include "config.hpp"
#include "transport/tcp_transport.hpp"
#include "nvs_config_store.hpp"
#include "network/tcp_socket.hpp"
#include "web_server.hpp"

namespace {
constexpr const char* kTag = "deye_hub_v3";
} // namespace

extern "C" void app_main(void) {
    const esp_app_desc_t* app_desc = esp_app_get_description();
    ESP_LOGI(kTag, "Deye Hub v3");
    ESP_LOGI(kTag, "version=%s", app_desc ? app_desc->version : "unknown");
    ESP_LOGI(kTag, "core: scheduler/store/link (Solarman V5 codec, read-only)");
    ESP_LOGI(kTag, "web: HTTP server + WebSocket on port 8765");

    // Инициализация TCP/IP-стека (lwIP) обязательна до любых вызовов сокетов/DNS.
    if (esp_netif_init() != ESP_OK) {
        ESP_LOGE(kTag, "failed to init esp_netif (TCP/IP stack)");
    }
    if (esp_event_loop_create_default() != ESP_OK) {
        ESP_LOGE(kTag, "failed to create default event loop");
    }

    deye::Store store;
    deye::RetryPolicy retry_policy;
    deye::TransportBudget budget;
    deye::Scheduler scheduler;
    deye::SolarmanV5Link link(&retry_policy, &budget, "test-device");

    // TCP transport (ESP-IDF lwIP) wired to SolarmanV5Link via IByteStream.
    deye_hal::NvsConfigStore config_store;
    if (!config_store.init()) {
        ESP_LOGE(kTag, "failed to init NVS config store");
    }

    auto socket = std::make_unique<deye_hal::TcpSocket>();
    deye::TransportConfig transport_cfg{};
    // owner: укажите IP логгера LSW5 (конфигурируется через веб-UI / NVS).
    transport_cfg.host = "";  // пусто = скан отключён
    transport_cfg.port = 8899;
    transport_cfg.timeout_ms = 5000;

    deye::TCPTransport transport(std::move(socket));
    if (transport.connect(transport_cfg)) {
        link.set_stream(&transport);
        ESP_LOGI(kTag, "tcp transport connected");
    } else {
        ESP_LOGW(kTag, "tcp transport connect failed: %s", transport.last_error().c_str());
    }

    deye::WebServer web_server;
    if (web_server.start(&store, &config_store, 8765) != 0) {
        ESP_LOGE(kTag, "failed to start web server");
    }

    (void)store;
    (void)retry_policy;
    (void)budget;
    (void)scheduler;

    uint64_t now_ms = 0;
    uint32_t ticks = 0;
    for (;;) {
        scheduler.tick(now_ms);
        now_ms += 1000;
        ++ticks;
        if ((ticks % 30U) == 0U) {
            web_server.broadcast_registers();
            ESP_LOGI(kTag, "alive ticks=%" PRIu32 " pending=%zu store_size=%zu link_state=%d",
                     ticks, scheduler.get_pending_requests_count(), store.size(),
                     static_cast<int>(link.get_state()));
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
