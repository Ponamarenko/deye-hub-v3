#include "wifi_manager.hpp"

#include <cstring>
#include <sstream>
#include <iomanip>

#include "esp_log.h"
#include "esp_mac.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "driver/gpio.h"
#include "lwip/ip4_addr.h"
#include "nvs_config_store.hpp"

namespace deye_hal {

namespace {
constexpr const char* kTag = "wifi_manager";

// NVS keys for Wi-Fi credentials.
constexpr const char* kNsStaSsid = "wifi.sta_ssid";
constexpr const char* kNsStaPassKey = "wifi.sta_password";
constexpr const char* kNsApSsid = "wifi.ap_ssid";
constexpr const char* kNsApPassKey = "wifi.ap_password";

// BOOT button GPIO (ESP32-S3 SuperMini).
constexpr gpio_num_t kBootGpio = GPIO_NUM_0;

// AP password minimum length.
constexpr size_t kApPasswordMinLen = 10;

// Time to try STA connection before falling back to AP (ms).
constexpr uint32_t kStaTimeoutMs = 60000;
} // namespace

WiFiManager::WiFiManager() {
    // AP SSID will be generated on first use from MAC address.
}

WiFiManager::~WiFiManager() {
    stop();
}

bool WiFiManager::init() {
    ESP_LOGI(kTag, "init: initialising TCP/IP stack and event loop");

    esp_err_t err;
    // esp_netif_init() is idempotent: if already initialised, it returns
    // ESP_ERR_INVALID_STATE which is not fatal here.
    err = esp_netif_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(kTag, "init: esp_netif_init() failed: %d", err);
        return false;
    }
    // esp_event_loop_create_default() is idempotent-ish: if already created,
    // it returns ESP_ERR_INVALID_STATE which is not fatal here.
    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(kTag, "init: esp_event_loop_create_default() failed: %d", err);
        return false;
    }

    ap_netif_ = esp_netif_create_default_wifi_ap();
    sta_netif_ = esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    if (esp_wifi_init(&cfg) != ESP_OK) {
        ESP_LOGE(kTag, "init: esp_wifi_init() failed");
        return false;
    }

    // Register event handlers.
    esp_event_handler_instance_t instance_any_id;
    esp_event_handler_instance_t instance_got_ip;
    esp_event_handler_instance_t instance_sta_start;
    esp_event_handler_instance_t instance_ap_start;

    if (esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                            &WiFiManager::static_event_handler, this,
                                            &instance_any_id) != ESP_OK) {
        ESP_LOGE(kTag, "init: failed to register WIFI_EVENT handler");
        return false;
    }
    if (esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                            &WiFiManager::static_event_handler, this,
                                            &instance_got_ip) != ESP_OK) {
        ESP_LOGE(kTag, "init: failed to register IP_EVENT handler");
        return false;
    }

    // Wi-Fi storage in NVS (credentials persist across reboots).
    esp_wifi_set_storage(WIFI_STORAGE_RAM);

    set_state(State::Starting);
    ESP_LOGI(kTag, "init: Wi-Fi stack initialised");
    return true;
}

std::string WiFiManager::generate_ap_ssid() {
    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    std::stringstream ss;
    ss << "DeyeHub-"
       << std::hex << std::uppercase << std::setfill('0')
       << std::setw(2) << static_cast<unsigned>(mac[4])
       << std::setw(2) << static_cast<unsigned>(mac[5]);
    return ss.str();
}

std::string WiFiManager::generate_ap_password() {
    // 16 random alphanumeric characters (>= 10 minimum).
    const char* charset = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    const size_t charset_len = std::strlen(charset);
    std::string password;
    password.reserve(16);
    for (size_t i = 0; i < 16; ++i) {
        password += charset[static_cast<size_t>(esp_random()) % charset_len];
    }
    return password;
}

bool WiFiManager::start_ap() {
    if (state_ == State::AP) {
        return true;
    }

    // Try to load existing AP credentials from NVS.
    if (!load_ap_credentials()) {
        ap_ssid_ = generate_ap_ssid();
        ap_password_ = generate_ap_password();
        if (!store_ap_credentials()) {
            ESP_LOGE(kTag, "start_ap: failed to store AP credentials in NVS");
            // Continue anyway — credentials will be regenerated next boot.
        }
        ESP_LOGI(kTag, "start_ap: new AP credentials generated");
        ESP_LOGI(kTag, "start_ap: AP SSID=%s", ap_ssid_.c_str());
        ESP_LOGI(kTag, "start_ap: AP password=%s", ap_password_.c_str());
    } else {
        ESP_LOGI(kTag, "start_ap: using stored AP credentials");
        ESP_LOGI(kTag, "start_ap: AP SSID=%s", ap_ssid_.c_str());
        ESP_LOGI(kTag, "start_ap: AP password=%s", ap_password_.c_str());
    }

    wifi_config_t ap_config = {};
    std::strncpy(reinterpret_cast<char*>(ap_config.ap.ssid), ap_ssid_.c_str(),
                 sizeof(ap_config.ap.ssid) - 1);
    ap_config.ap.ssid_len = std::strlen(ap_ssid_.c_str());
    std::strncpy(reinterpret_cast<char*>(ap_config.ap.password), ap_password_.c_str(),
                 sizeof(ap_config.ap.password) - 1);
    ap_config.ap.channel = 1;
    ap_config.ap.authmode = WIFI_AUTH_WPA2_PSK;
    ap_config.ap.max_connection = 4;
    ap_config.ap.beacon_interval = 100;

    if (esp_wifi_set_mode(WIFI_MODE_AP) != ESP_OK) {
        ESP_LOGE(kTag, "start_ap: esp_wifi_set_mode(AP) failed");
        return false;
    }
    if (esp_wifi_set_config(WIFI_IF_AP, &ap_config) != ESP_OK) {
        ESP_LOGE(kTag, "start_ap: esp_wifi_set_config(AP) failed");
        return false;
    }
    if (esp_wifi_start() != ESP_OK) {
        ESP_LOGE(kTag, "start_ap: esp_wifi_start() failed");
        return false;
    }

    set_state(State::AP);
    ESP_LOGI(kTag, "start_ap: access point started");
    return true;
}

bool WiFiManager::connect_sta(const char* ssid, const char* password) {
    if (!ssid || ssid[0] == '\0') {
        ESP_LOGE(kTag, "connect_sta: empty SSID");
        return false;
    }

    // Stop AP if running, switch to STA mode.
    if (esp_wifi_set_mode(WIFI_MODE_STA) != ESP_OK) {
        ESP_LOGE(kTag, "connect_sta: esp_wifi_set_mode(STA) failed");
        return false;
    }

    wifi_config_t sta_config = {};
    std::strncpy(reinterpret_cast<char*>(sta_config.sta.ssid), ssid,
                 sizeof(sta_config.sta.ssid) - 1);
    if (password && password[0] != '\0') {
        std::strncpy(reinterpret_cast<char*>(sta_config.sta.password), password,
                     sizeof(sta_config.sta.password) - 1);
    }
    sta_config.sta.threshold.authmode = WIFI_AUTH_OPEN;
    sta_config.sta.pmf_cfg.capable = true;

    if (esp_wifi_set_config(WIFI_IF_STA, &sta_config) != ESP_OK) {
        ESP_LOGE(kTag, "connect_sta: esp_wifi_set_config(STA) failed");
        return false;
    }

    // Store credentials in NVS.
    if (!store_sta_credentials(ssid, password ? password : "")) {
        ESP_LOGE(kTag, "connect_sta: failed to store STA credentials in NVS");
    }

    set_state(State::STA_CONNECTING);
    if (esp_wifi_start() != ESP_OK) {
        ESP_LOGE(kTag, "connect_sta: esp_wifi_start() failed");
        set_state(State::STA_FAILED);
        return false;
    }
    if (esp_wifi_connect() != ESP_OK) {
        ESP_LOGE(kTag, "connect_sta: esp_wifi_connect() failed");
        set_state(State::STA_FAILED);
        return false;
    }

    ESP_LOGI(kTag, "connect_sta: connecting to SSID=%s", ssid);
    return true;
}

void WiFiManager::stop() {
    if (state_ == State::Stopped) {
        return;
    }
    esp_wifi_disconnect();
    esp_wifi_stop();
    esp_wifi_deinit();
    set_state(State::Stopped);
}

void WiFiManager::on_event(void* /*arg*/, esp_event_base_t event_base,
                           int32_t event_id, void* event_data) {
    if (event_base == WIFI_EVENT) {
        switch (event_id) {
            case WIFI_EVENT_AP_START:
                ESP_LOGI(kTag, "event: AP started");
                set_state(State::AP);
                break;
            case WIFI_EVENT_AP_STOP:
                ESP_LOGI(kTag, "event: AP stopped");
                break;
            case WIFI_EVENT_STA_START:
                ESP_LOGI(kTag, "event: STA started");
                break;
            case WIFI_EVENT_STA_CONNECTED: {
                wifi_event_sta_connected_t* conn =
                    static_cast<wifi_event_sta_connected_t*>(event_data);
                ESP_LOGI(kTag, "event: STA connected to SSID=%s",
                         conn->ssid);
                break;
            }
            case WIFI_EVENT_STA_DISCONNECTED: {
                wifi_event_sta_disconnected_t* disc =
                    static_cast<wifi_event_sta_disconnected_t*>(event_data);
                ESP_LOGW(kTag, "event: STA disconnected from SSID, reason=%d",
                         disc->reason);
                if (state_ == State::STA_CONNECTING) {
                    set_state(State::STA_FAILED);
                } else if (state_ == State::STA_CONNECTED) {
                    set_state(State::STA_FAILED);
                }
                break;
            }
            default:
                break;
        }
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* ip_event = static_cast<ip_event_got_ip_t*>(event_data);
        char buf[16];
esp_ip4addr_ntoa(&ip_event->ip_info.ip, buf, sizeof(buf));
std::string ip(buf);
        sta_ip_ = ip;
        ESP_LOGI(kTag, "event: STA got IP %s", ip.c_str());
        set_state(State::STA_CONNECTED);
    }
}

void WiFiManager::static_event_handler(void* arg, esp_event_base_t event_base,
                                       int32_t event_id, void* event_data) {
    auto* self = static_cast<WiFiManager*>(arg);
    if (self) {
        self->on_event(arg, event_base, event_id, event_data);
    }
}

void WiFiManager::set_state(State new_state) {
    if (state_ == new_state) {
        return;
    }
    state_ = new_state;
    notify_state();
}

void WiFiManager::notify_state() {
    if (state_cb_) {
        state_cb_(state_, state_cb_user_);
    }
}

bool WiFiManager::store_ap_credentials() {
    NvsConfigStore store;
    if (!store.init()) {
        return false;
    }
    if (!store.set(kNsApSsid, ap_ssid_)) {
        return false;
    }
    return store.set(kNsApPassKey, ap_password_);
}

bool WiFiManager::load_ap_credentials() {
    NvsConfigStore store;
    if (!store.init()) {
        return false;
    }
    std::string ssid, password;
    if (!store.get(kNsApSsid, ssid) || !store.get(kNsApPassKey, password)) {
        return false;
    }
    ap_ssid_ = ssid;
    ap_password_ = password;
    return true;
}

bool WiFiManager::store_sta_credentials(const char* ssid, const char* password) {
    NvsConfigStore store;
    if (!store.init()) {
        return false;
    }
    if (!store.set(kNsStaSsid, ssid)) {
        return false;
    }
    return store.set(kNsStaPassKey, password ? password : "");
}

bool WiFiManager::load_sta_credentials(std::string& ssid,
                                      std::string& password) {
    NvsConfigStore store;
    if (!store.init()) {
        return false;
    }
    return store.get(kNsStaSsid, ssid) && store.get(kNsStaPassKey, password);
}

void WiFiManager::clear_sta_credentials() {
    NvsConfigStore store;
    if (!store.init()) {
        return;
    }
    store.remove(kNsStaSsid);
    store.remove(kNsStaPassKey);
}

void WiFiManager::set_state_callback(StateCallback cb, void* user_data) {
    state_cb_ = cb;
    state_cb_user_ = user_data;
}

bool WiFiManager::reset_settings() {
    ESP_LOGW(kTag, "reset_settings: clearing Wi-Fi and web password settings");

    stop();

    NvsConfigStore store;
    if (store.init()) {
        store.remove(kNsStaSsid);
        store.remove(kNsStaPassKey);
        store.remove(kNsApSsid);
        store.remove(kNsApPassKey);
        store.remove("web.password");
    }

    ap_ssid_.clear();
    ap_password_.clear();
    sta_ip_.clear();
    set_state(State::Unknown);

    ESP_LOGW(kTag, "reset_settings: settings cleared");
    return true;
}

} // namespace deye_hal
