#include <atomic>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>

#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_app_desc.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"

// Self-check result and failure counter (Wave 1 item 4, section 5 of manual).
// The counter survives reboots via NVS; after 3 consecutive failures the
// main firmware switches to emergency (factory) firmware.
#include "scheduler/scheduler.hpp"
#include "wifi_provisioning.hpp"
#include "store/store.hpp"
#include "link/solarman_v5_link.hpp"
#include "link/retry_policy.hpp"
#include "link/transport_budget.hpp"
#include "config.hpp"
#include "transport/tcp_transport.hpp"
#include "nvs_config_store.hpp"
#include "network/tcp_socket.hpp"
#include "network/wifi_manager.hpp"
#include "web_server.hpp"
#include "session.hpp"
#include "led_controller.hpp"

namespace {

constexpr const char* kTag = "deye_hub_v3";

// Self-check result and failure counter (Wave 1 item 4, section 5 of manual).
// The counter survives reboots via NVS; after 3 consecutive failures the
// main firmware switches to emergency (factory) firmware.
static bool g_startup_self_check_ok = false;
static constexpr const char* kNsSelfCheckFails = "sc_fail";
static constexpr uint32_t kMaxSelfCheckFails = 3;

// NVS keys for transport (logger) configuration.
constexpr const char* kNsLoggerHost = "logger.host";
constexpr const char* kNsLoggerPort = "logger.port";

// BOOT button: hold for 5 seconds to reset Wi-Fi and web password settings.
constexpr gpio_num_t kBootGpio = GPIO_NUM_0;
constexpr uint32_t kBootHoldMs = 5000;
constexpr uint32_t kBootEmergencyMs = 10000;

// Main loop tick interval (ms): fine enough to react to Wi-Fi events quickly.
constexpr uint32_t kTickMs = 250;
// Alive log every 30 s (120 ticks at 250 ms).
constexpr uint32_t kAliveTicks = 30000U / kTickMs;

// Parse decimal string to uint16_t without exceptions (returns false on failure).
bool parse_u16(const char* str, uint16_t& out) {
    if (!str || str[0] == '\0') {
        return false;
    }
    char* end = nullptr;
    long val = std::strtol(str, &end, 10);
    if (end == str || *end != '\0' || val < 0 || val > 65535) {
        return false;
    }
    out = static_cast<uint16_t>(val);
    return true;
}

} // namespace

// Startup self-check: verifies the subsystems the main firmware depends on
// before marking the running OTA app as valid (cancels bootloader rollback).
static bool run_startup_self_check(
    const deye_hal::WiFiManager& wifi_manager,
    deye_web::WebServer& web_server,
    deye_hal::NvsConfigStore& config_store) {
    bool ok = true;

    // 1. TCP/IP stack and event loop must be up (already initialized in app_main).
    if (esp_netif_init() != ESP_OK) {
        ESP_LOGE(kTag, "self-check: esp_netif_init failed");
        ok = false;
    }

    // 2. NVS config store must be readable (Wi-Fi credentials, logger address).
    if (!config_store.init()) {
        ESP_LOGE(kTag, "self-check: NVS config store init failed");
        ok = false;
    }

    // 3. Wi-Fi manager must be initialized (AP mode or STA configured).
    if (wifi_manager.state() == deye_hal::WiFiManager::State::Unknown) {
        ESP_LOGE(kTag, "self-check: Wi-Fi manager in unknown state");
        ok = false;
    }

    // 4. Web server must have started (serves OTA upload and configuration).
    if (!web_server.is_running()) {
        ESP_LOGE(kTag, "self-check: web server not started");
        ok = false;
    }

    // 5. OTA subsystem: next update partition must exist for future OTA updates.
    const esp_partition_t* next_update = esp_ota_get_next_update_partition(nullptr);
    if (!next_update) {
        ESP_LOGE(kTag, "self-check: no OTA update partition found");
        ok = false;
    }

    return ok;
}

extern "C" void app_main(void) {
    const esp_app_desc_t* app_desc = esp_app_get_description();
    ESP_LOGI(kTag, "Deye Hub v3");
    ESP_LOGI(kTag, "version=%s", app_desc ? app_desc->version : "unknown");
    ESP_LOGI(kTag, "core: scheduler/store/link (Solarman V5 codec, read-only)");
    ESP_LOGI(kTag, "web: HTTP server + WebSocket on port 80");

    // Инициализация TCP/IP-стека (lwIP) обязательна до любых вызовов сокетов/DNS.
    if (esp_netif_init() != ESP_OK) {
        ESP_LOGE(kTag, "failed to init esp_netif (TCP/IP stack)");
    }
    if (esp_event_loop_create_default() != ESP_OK) {
        ESP_LOGE(kTag, "failed to create default event loop");
    }

    // NVS config store (holds passwords, Wi-Fi credentials, logger address).
    deye_hal::NvsConfigStore config_store;
    if (!config_store.init()) {
        ESP_LOGE(kTag, "failed to init NVS config store");
    }

    // LED controller (shared component using Espressif led_strip).
    deye_hal::LedController led;
    if (!led.init(config_store)) {
        ESP_LOGE(kTag, "LED init failed");
    }
    led.set_state(deye_hal::LedState::MAIN_NO_WIFI); // Start in main no-WiFi state

    // Core objects.
    deye::Store store;
    deye::RetryPolicy retry_policy;
    deye::TransportBudget budget;
    deye::Scheduler scheduler;
    deye::SolarmanV5Link link(&retry_policy, &budget, "deye-hub-v3");

    // Read logger address from NVS (empty = transport disabled).
    deye::TransportConfig transport_cfg{};
    transport_cfg.port = 8899;
    transport_cfg.timeout_ms = 5000;
    transport_cfg.retry_interval_ms = 10000;
    transport_cfg.max_retries = 3;
    transport_cfg.device_id = "deye-hub-v3";

    std::string logger_host;
    if (config_store.get(kNsLoggerHost, logger_host)) {
        transport_cfg.host = logger_host;
    }
    std::string logger_port_str;
    if (config_store.get(kNsLoggerPort, logger_port_str)) {
        uint16_t port = 0;
        if (parse_u16(logger_port_str.c_str(), port)) {
            transport_cfg.port = port;
        }
    }

    // TCP transport (ESP-IDF lwIP) wired to SolarmanV5Link via IByteStream.
    auto socket = std::make_unique<deye_hal::TcpSocket>();
    deye::TCPTransport transport(std::move(socket));

    // Attempt initial transport connect only if host is configured.
    // Wi-Fi may not be up yet; connect will fail gracefully and can be
    // retried from the main loop when STA is connected.
    if (!transport_cfg.host.empty()) {
        if (transport.connect(transport_cfg)) {
            link.set_stream(&transport);
            ESP_LOGI(kTag, "tcp transport connected to %s:%u",
                     transport_cfg.host.c_str(), transport_cfg.port);
        } else {
            ESP_LOGW(kTag, "tcp transport connect failed: %s",
                     transport.last_error().c_str());
        }
    } else {
        ESP_LOGI(kTag, "logger host not configured; TCP transport disabled");
    }

    // Wi-Fi manager: AP by default, STA after owner configures home network.
    deye_hal::WiFiManager wifi_manager;
    if (!wifi_manager.init()) {
        ESP_LOGE(kTag, "failed to init Wi-Fi manager");
    }

    // Web server (started before Wi-Fi so it can serve the AP page).
    std::atomic<bool> credentials_saved_flag{false};
    deye_web::WebServer web_server;
    web_server.set_wifi_manager(&wifi_manager);
    web_server.set_credentials_saved_callback([&credentials_saved_flag]() {
        credentials_saved_flag.store(true);
    });
    if (web_server.start(&store, &config_store, 80) != 0) {
        ESP_LOGE(kTag, "failed to start web server");
    }

    // Section 5 of manual: count emergency reboots by esp_reset_reason().
    // Panic/watchdog reboots increment the counter; power loss does not.
    // Counter resets after stable operation (mark_app_valid).
    esp_reset_reason_t reset_reason = esp_reset_reason();
    bool emergency_reboot = (reset_reason == ESP_RST_PANIC ||
                            reset_reason == ESP_RST_WDT ||
                            reset_reason == ESP_RST_INT_WDT ||
                            reset_reason == ESP_RST_TASK_WDT);
    ESP_LOGI(kTag, "reset reason: %d (emergency=%s)", (int)reset_reason,
             emergency_reboot ? "yes" : "no");

    // Read failure counter from NVS.
    std::string fail_count_str;
    uint32_t fail_count = 0;
    if (config_store.get(kNsSelfCheckFails, fail_count_str)) {
        char* end = nullptr;
        long v = std::strtol(fail_count_str.c_str(), &end, 10);
        if (end != fail_count_str.c_str() && *end == '\0' && v >= 0) {
            fail_count = static_cast<uint32_t>(v);
        }
    }

    if (emergency_reboot) {
        ++fail_count;
        if (!config_store.set(kNsSelfCheckFails, std::to_string(fail_count))) {
            ESP_LOGE(kTag, "failed to save self-check failure counter to NVS");
        }
        ESP_LOGW(kTag, "emergency reboot detected (%" PRIu32 " of %" PRIu32 ")",
                 fail_count, kMaxSelfCheckFails);
    }

    // Section 5: after 3 consecutive emergency reboots switch to emergency
    // (factory) firmware.
    if (fail_count >= kMaxSelfCheckFails) {
        ESP_LOGW(kTag, "3 consecutive emergency reboots: switching to "
                       "emergency firmware (factory partition)");
        const esp_partition_t* factory = esp_partition_find_first(
            ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, nullptr);
        if (factory && esp_ota_set_boot_partition(factory) == ESP_OK) {
            esp_restart();
        } else {
            ESP_LOGE(kTag, "Failed to set boot partition to factory");
        }
    }

    // Section 5: do NOT call mark_app_valid immediately at start.
    // Confirm the image only after:
    //   - web server responds (is_running)
    //   - if Wi-Fi is configured, got IP within 5 minutes
    // This is deferred to the main loop via g_startup_self_check_ok.
    g_startup_self_check_ok = false;

    // Wi-Fi provisioning automaton (AGENTS.md §7): single owner of retry/grace logic.
    std::string sta_ssid, sta_password;
    bool has_credentials = wifi_manager.load_sta_credentials(sta_ssid, sta_password) &&
                           !sta_ssid.empty();
    deye_core::WifiProvisioning provisioning;
    provisioning.init(has_credentials, 0);

    auto apply_wifi_command = [&](deye_core::WifiProvisioningCommand cmd) {
        switch (cmd) {
            case deye_core::WifiProvisioningCommand::START_AP:
                if (!wifi_manager.start_ap()) ESP_LOGE(kTag, "START_AP failed");
                break;
            case deye_core::WifiProvisioningCommand::STOP_AP:
                if (!wifi_manager.stop_ap_only()) ESP_LOGE(kTag, "STOP_AP failed");
                break;
            case deye_core::WifiProvisioningCommand::CONNECT_STA:
                if (!wifi_manager.connect_sta_with_saved()) {
                    ESP_LOGW(kTag, "CONNECT_STA failed: %s", wifi_manager.last_error());
                }
                break;
            case deye_core::WifiProvisioningCommand::DISCONNECT_STA:
                wifi_manager.disconnect_sta();
                break;
            case deye_core::WifiProvisioningCommand::NONE:
                break;
        }
    };

    // BOOT button setup (active low on ESP32-S3 SuperMini).
    gpio_reset_pin(kBootGpio);
    gpio_set_direction(kBootGpio, GPIO_MODE_INPUT);
    gpio_set_pull_mode(kBootGpio, GPIO_PULLUP_ONLY);

    uint64_t now_ms = 0;
    uint32_t ticks = 0;
    uint64_t boot_press_start_ms = 0;  // FIXED: was uint32_t, caused bug after 49 days
    bool boot_pressed = false;
    bool transport_connected = false;
    auto prev_wifi_state = wifi_manager.state();

    for (;;) {
        scheduler.tick(now_ms);
        now_ms += kTickMs;
        ++ticks;
        const uint32_t now_ms32 = static_cast<uint32_t>(now_ms);

        // Deliver HTTP /save notification into the single-threaded automaton.
        if (credentials_saved_flag.exchange(false)) {
            provisioning.OnCredentialsSaved(now_ms32);
        }

        // Translate HAL state transitions into automaton events.
        const auto cur_wifi_state = wifi_manager.state();
        if (cur_wifi_state == deye_hal::WiFiManager::State::STA_CONNECTED &&
            prev_wifi_state != deye_hal::WiFiManager::State::STA_CONNECTED) {
            provisioning.OnStaConnected(now_ms32);
        } else if (cur_wifi_state == deye_hal::WiFiManager::State::STA_FAILED &&
                   (prev_wifi_state == deye_hal::WiFiManager::State::STA_CONNECTED ||
                    prev_wifi_state == deye_hal::WiFiManager::State::STA_CONNECTING)) {
            provisioning.OnStaDisconnected(now_ms32);
        }
        prev_wifi_state = cur_wifi_state;

        apply_wifi_command(provisioning.tick(now_ms32));

        // Update LED based on Wi-Fi state and firmware type.
        if (wifi_manager.sta_connected()) {
            led.set_state(deye_hal::LedState::MAIN_OK); // green solid
        } else if (wifi_manager.ap_active()) {
            led.set_state(deye_hal::LedState::MAIN_NO_WIFI); // green blink
        }

        // Update LED blink state.
        led.tick(now_ms32);

        // Section 5 of manual: deferred image confirmation.
        // Mark app valid only after web server responds AND (if Wi-Fi is
        // configured) got IP within 5 minutes (300 s).
        if (!g_startup_self_check_ok) {
            static constexpr uint32_t kMarkValidTimeoutMs = 300000; // 5 minutes
            static uint64_t mark_valid_start_ms = 0;
            if (mark_valid_start_ms == 0) {
                mark_valid_start_ms = now_ms;
            }

            bool web_ok = web_server.is_running();
            bool wifi_ok = true;
            if (has_credentials) {
                // If Wi-Fi is configured, require IP within 5 minutes.
                if (!wifi_manager.sta_connected()) {
                    if ((now_ms - mark_valid_start_ms) > kMarkValidTimeoutMs) {
                        // Timed out waiting for IP -> mark invalid.
                        ESP_LOGE(kTag, "timed out waiting for Wi-Fi IP; marking app invalid");
                        esp_ota_mark_app_invalid_rollback_and_reboot();
                        return;
                    }
                    wifi_ok = false;
                }
            }

            if (web_ok && wifi_ok) {
                esp_err_t err = esp_ota_mark_app_valid_cancel_rollback();
                if (err == ESP_OK) {
                    ESP_LOGI(kTag, "image confirmed: web server responds, Wi-Fi OK");
                    g_startup_self_check_ok = true;
                    // Reset failure counter after stable operation.
                    if (!config_store.set(kNsSelfCheckFails, "0")) {
                        ESP_LOGE(kTag, "failed to reset self-check failure counter");
                    }
                } else {
                    ESP_LOGE(kTag, "esp_ota_mark_app_valid_cancel_rollback failed: %s",
                             esp_err_to_name(err));
                }
            }
        }

        // BOOT button hold detection: 5 seconds resets Wi-Fi + web password.
        // 10 seconds after boot triggers emergency firmware switch (action on release).
        int boot_level = gpio_get_level(kBootGpio);
        if (boot_level == 0) {  // button pressed (active low)
            if (!boot_pressed) {
                boot_pressed = true;
                boot_press_start_ms = now_ms;
            }
        } else {
            if (boot_pressed) {
                uint64_t held_ms = now_ms - boot_press_start_ms;
                if (held_ms >= kBootEmergencyMs) {  // 10 seconds -> emergency firmware switch
                    ESP_LOGW(kTag, "BOOT held %llums: switching to emergency firmware",
                             held_ms);
                    // Switch to emergency firmware by setting otadata to factory
                    const esp_partition_t* factory = esp_partition_find_first(
                        ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, nullptr);
                    if (factory) {
                        esp_err_t err = esp_ota_set_boot_partition(factory);
                        if (err == ESP_OK) {
                            ESP_LOGI(kTag, "Set boot partition to factory (emergency), restarting...");
                            esp_restart();
                        } else {
                            ESP_LOGE(kTag, "Failed to set boot partition: %s", esp_err_to_name(err));
                        }
                    } else {
                        ESP_LOGE(kTag, "Factory partition not found");
                    }
                } else if (held_ms >= kBootHoldMs) {  // 5 seconds -> reset settings
                    ESP_LOGW(kTag, "BOOT held %llums: resetting Wi-Fi and web password",
                             held_ms);
                    wifi_manager.reset_settings();
                    provisioning.OnNoCredentials(now_ms32);
                    transport_connected = false;
                }
                boot_pressed = false;
                boot_press_start_ms = 0;
            }
        }

        // When STA is connected and transport has a host but is not connected,
        // try to connect the transport.
        if (!transport_connected && !transport_cfg.host.empty() &&
            wifi_manager.state() == deye_hal::WiFiManager::State::STA_CONNECTED) {
            if (transport.connect(transport_cfg)) {
                link.set_stream(&transport);
                transport_connected = true;
                ESP_LOGI(kTag, "tcp transport connected to %s:%u",
                         transport_cfg.host.c_str(), transport_cfg.port);
            } else {
                ESP_LOGW(kTag, "tcp transport connect failed: %s",
                         transport.last_error().c_str());
            }
        }

        if ((ticks % kAliveTicks) == 0U) {
            web_server.broadcast_registers();
            ESP_LOGI(kTag, "alive ticks=%" PRIu32 " pending=%zu store_size=%zu wifi=%d prov=%s",
                     ticks, scheduler.get_pending_requests_count(), store.size(),
                     static_cast<int>(wifi_manager.state()),
                     deye_core::wifi_provisioning_state_name(provisioning.state()));
            if (wifi_manager.ap_active()) {
                ESP_LOGI(kTag, "setup AP: SSID=%s (WPA2-PSK, setup only), web port 80",
                         wifi_manager.ap_ssid());
            }
        }
        vTaskDelay(pdMS_TO_TICKS(kTickMs));
    }
}