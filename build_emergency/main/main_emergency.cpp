/*
 * Emergency firmware for Deye Hub v3.
 * Minimal build: Wi-Fi setup (AGENTS.md §7), web server for OTA upload,
 * LED status, no inverter polling.
 * Lives in factory partition (2 MB), not updated via OTA.
 */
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

#include "deye_config/config.hpp"
#include "deye_hal/nvs_config_store.hpp"
#include "deye_hal/network/wifi_manager.hpp"
#include "deye_core/store/store.hpp"
#include "deye_core/link/retry_policy.hpp"
#include "deye_core/link/transport_budget.hpp"
#include "deye_core/wifi_provisioning.hpp"
#include "deye_web/web_server.hpp"
#include "deye_web/session.hpp"
#include "deye_hal/led_controller.hpp"

namespace {

constexpr const char* kTag = "deye_hub_v3_emergency";

// NVS keys for transport (logger) configuration.
constexpr const char* kNsLoggerHost = "logger.host";
constexpr const char* kNsLoggerPort = "logger.port";

// BOOT button: hold for 5 seconds to reset Wi-Fi and web password.
// Hold for 10 seconds after boot to switch to emergency firmware (handled in main).
constexpr gpio_num_t kBootGpio = GPIO_NUM_0;
constexpr uint32_t kBootHoldMs = 5000;
constexpr uint32_t kBootEmergencyMs = 10000;

// Main loop tick interval (ms).
constexpr uint32_t kTickMs = 250;

} // namespace

extern "C" void app_main(void) {
    const esp_app_desc_t* app_desc = esp_app_get_description();
    ESP_LOGI(kTag, "Deye Hub v3 Emergency Firmware");
    ESP_LOGI(kTag, "version=%s", app_desc ? app_desc->version : "unknown");
    ESP_LOGI(kTag, "partition=factory (emergency)");

    // Initialize TCP/IP stack (lwIP).
    if (esp_netif_init() != ESP_OK) {
        ESP_LOGE(kTag, "failed to init esp_netif");
    }
    if (esp_event_loop_create_default() != ESP_OK) {
        ESP_LOGE(kTag, "failed to create default event loop");
    }

    // NVS config store.
    deye_hal::NvsConfigStore config_store;
    if (!config_store.init()) {
        ESP_LOGE(kTag, "failed to init NVS config store");
    }

    // LED controller (shared component using Espressif led_strip).
    deye_hal::LedController led;
    if (!led.init(config_store)) {
        ESP_LOGE(kTag, "LED init failed");
    }
    led.set_state(deye_hal::LedState::EMERGENCY_NO_WIFI); // Start in emergency no-WiFi state

    // Core objects (minimal: no scheduler, no link, no inverter polling).
    deye::Store store;
    deye::RetryPolicy retry_policy;
    deye::TransportBudget budget;
    (void)retry_policy; // unused in emergency firmware
    (void)budget;       // unused in emergency firmware

    // Wi-Fi manager.
    deye_hal::WiFiManager wifi_manager;
    if (!wifi_manager.init()) {
        ESP_LOGE(kTag, "failed to init Wi-Fi manager");
    }

    // Web server.
    std::atomic<bool> credentials_saved_flag{false};
    deye_web::WebServer web_server;
    web_server.set_wifi_manager(&wifi_manager);
    web_server.set_credentials_saved_callback([&credentials_saved_flag]() {
        credentials_saved_flag.store(true);
    });
    if (web_server.start(&store, &config_store, 80) != 0) {
        ESP_LOGE(kTag, "failed to start web server");
    }

    // Wi-Fi provisioning automaton.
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

    // BOOT button.
    gpio_reset_pin(kBootGpio);
    gpio_set_direction(kBootGpio, GPIO_MODE_INPUT);
    gpio_set_pull_mode(kBootGpio, GPIO_PULLUP_ONLY);

    uint64_t now_ms = 0;
    uint32_t ticks = 0;
    uint64_t boot_press_start_ms = 0;
    bool boot_pressed = false;
    auto prev_wifi_state = wifi_manager.state();

    for (;;) {
        now_ms += kTickMs;
        ++ticks;
        const uint32_t now_ms32 = static_cast<uint32_t>(now_ms);

        // Wi-Fi provisioning events.
        if (credentials_saved_flag.exchange(false)) {
            provisioning.OnCredentialsSaved(now_ms32);
        }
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
            led.set_state(deye_hal::LedState::EMERGENCY_OK); // blue solid
        } else if (wifi_manager.ap_active()) {
            led.set_state(deye_hal::LedState::EMERGENCY_NO_WIFI); // blue blink
        }

        // Update LED blink state.
        led.tick(now_ms32);

        // BOOT button hold detection.
        int boot_level = gpio_get_level(kBootGpio);
        if (boot_level == 0) {
            if (!boot_pressed) {
                boot_pressed = true;
                boot_press_start_ms = now_ms;
            }
        } else {
            if (boot_pressed) {
                uint64_t held_ms = now_ms - boot_press_start_ms;
                if (held_ms >= kBootEmergencyMs) {
                    ESP_LOGW(kTag, "BOOT held %llums: already in emergency firmware", held_ms);
                } else if (held_ms >= kBootHoldMs) {
                    ESP_LOGW(kTag, "BOOT held %llums: resetting Wi-Fi and web password", held_ms);
                    wifi_manager.reset_settings();
                    provisioning.OnNoCredentials(now_ms32);
                }
                boot_pressed = false;
                boot_press_start_ms = 0;
            }
        }

        // Alive log every 30 s.
        if ((ticks % (30000 / kTickMs)) == 0U) {
            ESP_LOGI(kTag, "alive ticks=%" PRIu32 " store_size=%zu wifi=%d prov=%d",
                     ticks, store.size(),
                     static_cast<int>(wifi_manager.state()),
                     static_cast<int>(provisioning.state()));
            if (wifi_manager.ap_active()) {
                ESP_LOGI(kTag, "setup AP: SSID=%s (WPA2-PSK, setup only), web port 80",
                         wifi_manager.ap_ssid());
            }
        }
        vTaskDelay(pdMS_TO_TICKS(kTickMs));
    }
}