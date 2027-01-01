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
#include "driver/rmt_tx.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_app_desc.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"

#include "config.hpp"
#include "nvs_config_store.hpp"
#include "network/wifi_manager.hpp"
#include "store/store.hpp"
#include "link/retry_policy.hpp"
#include "link/transport_budget.hpp"
#include "wifi_provisioning.hpp"
#include "web_server.hpp"
#include "session.hpp"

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

// LED (WS2812 on GPIO48 by default, configurable via NVS)
constexpr gpio_num_t kDefaultLedGpio = GPIO_NUM_48;
constexpr const char* kNsLedGpio = "led.gpio";

enum class LedState {
    MAIN_OK,           // green solid
    MAIN_NO_WIFI,      // green blink
    EMERGENCY_OK,      // blue solid
    EMERGENCY_NO_WIFI, // blue blink
    UPDATING           // yellow blink
};

struct LedColor {
    uint8_t r, g, b;
};

constexpr LedColor GREEN = {0, 32, 0};   // low brightness
constexpr LedColor BLUE = {0, 0, 32};
constexpr LedColor YELLOW = {32, 32, 0};
constexpr LedColor OFF = {0, 0, 0};

class LedController {
public:
    LedController() : channel_(nullptr), gpio_(kDefaultLedGpio), state_(LedState::MAIN_NO_WIFI), blink_on_(false) {}

    ~LedController() {
        if (channel_) {
            rmt_del_channel(channel_);
        }
    }

    bool init(gpio_num_t gpio) {
        gpio_ = gpio;
        rmt_tx_channel_config_t tx_config = {};
        tx_config.clk_src = RMT_CLK_SRC_DEFAULT;
        tx_config.gpio_num = gpio_;
        tx_config.mem_block_symbols = 64;
        tx_config.resolution_hz = 10 * 1000 * 1000; // 10 MHz
        tx_config.trans_queue_depth = 4;
        esp_err_t err = rmt_new_tx_channel(&tx_config, &channel_);
        if (err != ESP_OK) {
            ESP_LOGE(kTag, "rmt_new_tx_channel failed: %s", esp_err_to_name(err));
            return false;
        }
        err = rmt_enable(channel_);
        if (err != ESP_OK) {
            ESP_LOGE(kTag, "rmt_enable failed: %s", esp_err_to_name(err));
            return false;
        }
        ESP_LOGI(kTag, "LED initialized on GPIO %d", gpio_);
        return true;
    }

    void set_state(LedState s) {
        state_ = s;
    }

    void tick(uint32_t now_ms) {
        static uint32_t last_blink = 0;
        if (now_ms - last_blink >= 500) { // 500 ms blink period
            last_blink = now_ms;
            blink_on_ = !blink_on_;
            update_led();
        }
    }

private:
    void update_led() {
        LedColor color = OFF;
        bool on = true;

        switch (state_) {
            case LedState::MAIN_OK:
                color = GREEN;
                on = true;
                break;
            case LedState::MAIN_NO_WIFI:
                color = blink_on_ ? GREEN : OFF;
                break;
            case LedState::EMERGENCY_OK:
                color = BLUE;
                on = true;
                break;
            case LedState::EMERGENCY_NO_WIFI:
                color = blink_on_ ? BLUE : OFF;
                break;
            case LedState::UPDATING:
                color = blink_on_ ? YELLOW : OFF;
                break;
        }

        if (!channel_) return;

        // WS2812 timing: T0H=0.35us, T0L=0.9us, T1H=0.9us, T1L=0.35us (at 10 MHz: 3.5/9/9/3.5 ticks)
        // Use 8 ticks for 0, 16 ticks for 1 (simplified, works with 10 MHz)
        rmt_symbol_word_t symbols[24];
        uint8_t grb[3] = {color.g, color.r, color.b};
        int idx = 0;
        for (int i = 0; i < 3; ++i) {
            for (int b = 7; b >= 0; --b) {
                if (grb[i] & (1 << b)) {
                    symbols[idx++] = (rmt_symbol_word_t){{16, 1, 0, 0}}; // 1
                } else {
                    symbols[idx++] = (rmt_symbol_word_t){{8, 1, 0, 0}};  // 0
                }
            }
        }
        // Reset pulse (50 us low) - add extra symbols
        symbols[idx++] = (rmt_symbol_word_t){{0, 1, 500, 0}};

        rmt_transmit_config_t tx_config = {};
        tx_config.loop_count = 0;
        esp_err_t err = rmt_transmit(channel_, nullptr, symbols, sizeof(rmt_symbol_word_t) * idx, &tx_config);
        if (err != ESP_OK) {
            ESP_LOGW(kTag, "rmt_transmit failed: %s", esp_err_to_name(err));
        }
    }

    rmt_channel_handle_t channel_;
    gpio_num_t gpio_;
    LedState state_;
    bool blink_on_;
};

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

    // Read LED GPIO from NVS (default GPIO48).
    int led_gpio = kDefaultLedGpio;
    std::string led_gpio_str;
    if (config_store.get(kNsLedGpio, led_gpio_str)) {
        int val = std::atoi(led_gpio_str.c_str());
        if (val >= 0 && val < 48) led_gpio = val;
    }

    // LED controller.
    LedController led;
    if (!led.init(static_cast<gpio_num_t>(led_gpio))) {
        ESP_LOGE(kTag, "LED init failed");
    }
    led.set_state(LedState::EMERGENCY_NO_WIFI); // Start in emergency no-WiFi state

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
            led.set_state(LedState::EMERGENCY_OK); // blue solid
        } else if (wifi_manager.ap_active()) {
            led.set_state(LedState::EMERGENCY_NO_WIFI); // blue blink
        }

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