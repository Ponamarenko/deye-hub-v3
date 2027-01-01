#pragma once

#include <cstdint>
#include <string>

#include "config.hpp"
#include "nvs_config_store.hpp"
#include "esp_log.h"
#include "driver/gpio.h"
#include "led_strip.h"

namespace deye_hal {

// LED states for both main and emergency firmware
enum class LedState {
    MAIN_OK,           // green solid
    MAIN_NO_WIFI,      // green blink
    EMERGENCY_OK,      // blue solid
    EMERGENCY_NO_WIFI, // blue blink
    UPDATING           // yellow blink
};

class LedController {
public:
    LedController() : strip_(nullptr), gpio_(GPIO_NUM_48), state_(LedState::MAIN_NO_WIFI) {}

    ~LedController() {
        if (strip_) {
            led_strip_del(strip_);
        }
    }

    // Initialize LED controller with GPIO from NVS (default GPIO48)
    bool init(deye_hal::NvsConfigStore& config_store) {
        constexpr const char* kNsLedGpio = "led.gpio";
        constexpr gpio_num_t kDefaultLedGpio = GPIO_NUM_48;

        int led_gpio = kDefaultLedGpio;
        std::string led_gpio_str;
        if (config_store.get(kNsLedGpio, led_gpio_str)) {
            int val = std::atoi(led_gpio_str.c_str());
            if (val >= 0 && val < 48) {
                led_gpio = val;
            }
        }
        gpio_ = static_cast<gpio_num_t>(led_gpio);

        led_strip_config_t led_config = {};
        led_config.strip_gpio_num = gpio_;
        led_config.max_leds = 1;
        led_config.led_model = LED_MODEL_WS2812;
        led_config.color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB;
        led_config.flags.invert_out = 0;

        led_strip_rmt_config_t rmt_config = {};
        rmt_config.clk_src = RMT_CLK_SRC_DEFAULT;
        rmt_config.resolution_hz = 10 * 1000 * 1000; // 10 MHz
        rmt_config.mem_block_symbols = 64;
        rmt_config.flags.with_dma = 0;

        esp_err_t err = led_strip_new_rmt_device(&led_config, &rmt_config, &strip_);
        if (err != ESP_OK) {
            ESP_LOGE("led", "led_strip_new_rmt_device failed: %s", esp_err_to_name(err));
            return false;
        }

        err = led_strip_clear(strip_);
        if (err != ESP_OK) {
            ESP_LOGE("led", "led_strip_clear failed: %s", esp_err_to_name(err));
        }

        ESP_LOGI("led", "LED initialized on GPIO %d using led_strip component", gpio_);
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

    // Get current LED GPIO for debugging
    gpio_num_t get_gpio() const { return gpio_; }

private:
    void update_led() {
        if (!strip_) return;

        uint8_t r = 0, g = 0, b = 0;
        bool on = true;

        switch (state_) {
            case LedState::MAIN_OK:
                r = 0; g = 32; b = 0; // low brightness green
                on = true;
                break;
            case LedState::MAIN_NO_WIFI:
                r = 0; g = 32; b = 0;
                on = blink_on_;
                break;
            case LedState::EMERGENCY_OK:
                r = 0; g = 0; b = 32; // low brightness blue
                on = true;
                break;
            case LedState::EMERGENCY_NO_WIFI:
                r = 0; g = 0; b = 32;
                on = blink_on_;
                break;
            case LedState::UPDATING:
                r = 32; g = 32; b = 0; // yellow
                on = blink_on_;
                break;
        }

        if (!on) {
            r = g = b = 0;
        }

        esp_err_t err = led_strip_set_pixel(strip_, 0, r, g, b);
        if (err != ESP_OK) {
            ESP_LOGW("led", "led_strip_set_pixel failed: %s", esp_err_to_name(err));
            return;
        }
        err = led_strip_refresh(strip_);
        if (err != ESP_OK) {
            ESP_LOGW("led", "led_strip_refresh failed: %s", esp_err_to_name(err));
        }
    }

    led_strip_handle_t strip_;
    gpio_num_t gpio_;
    LedState state_;
    bool blink_on_ = false;
};

} // namespace deye_hal