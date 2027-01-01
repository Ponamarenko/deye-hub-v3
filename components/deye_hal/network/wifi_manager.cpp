#include "wifi_manager.hpp"

#include <cstring>
#include <sstream>
#include <iomanip>

#include "esp_log.h"
#include "esp_mac.h"
#include "lwip/ip4_addr.h"
#include "nvs_config_store.hpp"

namespace deye_hal {

namespace {
constexpr const char* kTag = "wifi_manager";

// Human-readable reason for STA connection failure (shown in the portal).
const char* reason_text(int reason) {
    switch (reason) {
        case 201: return "Неверный пароль Wi-Fi";
        case 202: return "Сеть не найдена";
        case 204: return "Ошибка подключения к сети";
        case 205: return "Ошибка авторизации (WPA/EAP)";
        case 206: return "Сеть не поддерживает этот режим";
        case 207: return "Таймаут подключения";
        case 208: return "Связь с точкой доступа потеряна";
        case 210: return "Сеть временно недоступна";
        case 215: return "Неверный ключ / пароль";
        default: return reason ? "Не удалось подключиться к Wi-Fi" : "Подключение прервано";
    }
}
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

bool WiFiManager::start_ap() {
    if (state_ == State::AP) {
        return true;
    }

    // Generate AP SSID DeyeHub-XXXX from MAC if not already set (D10).
    if (ap_ssid_.empty()) {
        ap_ssid_ = generate_ap_ssid();
    }

    ESP_LOGI(kTag, "start_ap: setup AP SSID=%s (WPA2-PSK, setup only)",
             ap_ssid_.c_str());

    // If Wi-Fi is running (e.g. STA mode), stop it before switching mode
    // so the previous interface is cleanly torn down.
    if (state_ != State::Stopped && state_ != State::Unknown &&
        state_ != State::Starting) {
        esp_wifi_stop();
    }

    wifi_config_t ap_config = {};
    std::strncpy(reinterpret_cast<char*>(ap_config.ap.ssid), ap_ssid_.c_str(),
                 sizeof(ap_config.ap.ssid) - 1);
    ap_config.ap.ssid_len = std::strlen(ap_ssid_.c_str());
    ap_config.ap.channel = 1;
    // WPA2-PSK setup AP: password kProvisioningApPassword (D10).
    // Only for initial setup; disabled as soon as the home network is configured.
    ap_config.ap.authmode = WIFI_AUTH_WPA2_PSK;
    std::strncpy(reinterpret_cast<char*>(ap_config.ap.password),
                 kProvisioningApPassword,
                 sizeof(ap_config.ap.password) - 1);
    ap_config.ap.max_connection = 4;
    ap_config.ap.beacon_interval = 100;

    // APSTA: station interface is required for /scan even on a clean board (п.4).
    if (esp_wifi_set_mode(WIFI_MODE_APSTA) != ESP_OK) {
        ESP_LOGE(kTag, "start_ap: esp_wifi_set_mode(APSTA) failed");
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

    // Stop Wi-Fi (including AP if running) before switching to STA-only mode.
    // After this point the setup AP is disabled and will not be restarted.
    if (state_ != State::Stopped && state_ != State::Unknown &&
        state_ != State::Starting) {
        esp_wifi_stop();
    }
    if (esp_wifi_set_mode(WIFI_MODE_STA) != ESP_OK) {
        ESP_LOGE(kTag, "connect_sta: esp_wifi_set_mode(STA) failed");
        return false;
    }
    ap_ssid_.clear();
    sta_ip_.clear();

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
    if (!save_sta_credentials(ssid, password ? password : "")) {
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

void WiFiManager::set_pending_credentials(const char* ssid, const char* password) {
    pending_ssid_ = ssid ? ssid : "";
    pending_password_ = password ? password : "";
}

bool WiFiManager::commit_credentials() {
    if (pending_ssid_.empty()) {
        return true; // nothing new to commit
    }
    if (!save_sta_credentials(pending_ssid_.c_str(), pending_password_.c_str())) {
        ESP_LOGE(kTag, "commit_credentials: failed to store STA credentials in NVS");
        return false;
    }
    ESP_LOGI(kTag, "commit_credentials: saved SSID=%s after IP received",
             pending_ssid_.c_str());
    pending_ssid_.clear();
    pending_password_.clear();
    return true;
}

bool WiFiManager::connect_sta_with_saved() {
    std::string ssid = pending_ssid_;
    std::string password = pending_password_;
    if (ssid.empty()) {
        if (!load_sta_credentials(ssid, password) || ssid.empty()) {
            last_error_ = "Нет сохранённых настроек Wi-Fi";
            return false;
        }
    }
    if (ap_ssid_.empty()) {
        ap_ssid_ = generate_ap_ssid();
    }

    wifi_config_t ap_config = {};
    std::strncpy(reinterpret_cast<char*>(ap_config.ap.ssid), ap_ssid_.c_str(),
                 sizeof(ap_config.ap.ssid) - 1);
    ap_config.ap.ssid_len = std::strlen(ap_ssid_.c_str());
    ap_config.ap.channel = 1;
    ap_config.ap.authmode = WIFI_AUTH_WPA2_PSK;
    std::strncpy(reinterpret_cast<char*>(ap_config.ap.password),
                 kProvisioningApPassword, sizeof(ap_config.ap.password) - 1);
    ap_config.ap.max_connection = 4;
    ap_config.ap.beacon_interval = 100;

    wifi_config_t sta_config = {};
    std::strncpy(reinterpret_cast<char*>(sta_config.sta.ssid), ssid.c_str(),
                 sizeof(sta_config.sta.ssid) - 1);
    if (!password.empty()) {
        std::strncpy(reinterpret_cast<char*>(sta_config.sta.password), password.c_str(),
                     sizeof(sta_config.sta.password) - 1);
    }
    sta_config.sta.threshold.authmode = WIFI_AUTH_OPEN;
    sta_config.sta.pmf_cfg.capable = true;

    // APSTA: setup AP stays visible until the 60 s grace expires after online.
    wifi_mode_t mode = WIFI_MODE_NULL;
    if (esp_wifi_get_mode(&mode) != ESP_OK || (mode & WIFI_MODE_AP) == 0) {
        if (esp_wifi_set_mode(WIFI_MODE_APSTA) != ESP_OK) {
            last_error_ = "Не удалось переключить Wi-Fi в режим AP+STA";
            return false;
        }
    }
    if (esp_wifi_set_config(WIFI_IF_AP, &ap_config) != ESP_OK ||
        esp_wifi_set_config(WIFI_IF_STA, &sta_config) != ESP_OK) {
        last_error_ = "Не удалось настроить Wi-Fi";
        return false;
    }
    last_error_.clear();
    if (esp_wifi_start() != ESP_OK) {
        last_error_ = "Не удалось запустить Wi-Fi";
        return false;
    }
    if (esp_wifi_connect() != ESP_OK) {
        last_error_ = "Не удалось начать подключение";
        return false;
    }
    ESP_LOGI(kTag, "connect_sta_with_saved: connecting to SSID=%s (APSTA)", ssid.c_str());
    return true;
}

void WiFiManager::disconnect_sta() {
    esp_wifi_disconnect();
}

bool WiFiManager::stop_ap_only() {
    // Switch to STA-only without stopping the driver, so the home network
    // connection stays alive while the setup AP disappears.
    if (esp_wifi_set_mode(WIFI_MODE_STA) != ESP_OK) {
        ESP_LOGE(kTag, "stop_ap_only: esp_wifi_set_mode(STA) failed");
        return false;
    }
    ap_ip_.clear();
    if (state_ == State::AP || state_ == State::EmergencyAP ||
        state_ == State::APGraceAfterOnline) {
        set_state(state_ == State::AP ? State::Stopped : State::STA_CONNECTED);
    }
    ESP_LOGI(kTag, "stop_ap_only: setup AP turned off, STA kept");
    return true;
}

bool WiFiManager::ap_active() const {
    if (state_ == State::Stopped || state_ == State::Unknown ||
        state_ == State::Starting) {
        return false;
    }
    wifi_mode_t mode = WIFI_MODE_NULL;
    return (esp_wifi_get_mode(&mode) == ESP_OK) && ((mode & WIFI_MODE_AP) != 0);
}

const char* WiFiManager::ap_ip() const {
    return ap_ip_.c_str();
}

void WiFiManager::stop() {
    if (state_ == State::Stopped) {
        return;
    }
    esp_wifi_disconnect();
    esp_wifi_stop();
    // Keep the driver initialized: reset_settings()/BOOT re-enables the setup AP
    // right after stop(), which would fail with ESP_ERR_WIFI_NOT_INIT after deinit.
    set_state(State::Stopped);
}

void WiFiManager::on_event(void* /*arg*/, esp_event_base_t event_base,
                           int32_t event_id, void* event_data) {
    if (event_base == WIFI_EVENT) {
        switch (event_id) {
            case WIFI_EVENT_AP_START: {
                ESP_LOGI(kTag, "event: AP started");
                if (ap_netif_) {
                    esp_netif_ip_info_t ip_info{};
                    if (esp_netif_get_ip_info(ap_netif_, &ip_info) == ESP_OK) {
                        char buf[16];
                        esp_ip4addr_ntoa(&ip_info.ip, buf, sizeof(buf));
                        ap_ip_ = buf;
                    }
                }
                // Do not overwrite STA_CONNECTING / EmergencyAP states in AP+STA mode.
                if (state_ == State::Starting || state_ == State::Unknown ||
                    state_ == State::Stopped) {
                    set_state(State::AP);
                }
                break;
            }
            case WIFI_EVENT_AP_STOP:
                ESP_LOGI(kTag, "event: AP stopped");
                ap_ip_.clear();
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
                ++connection_failures_;
                last_disconnect_reason_ = disc->reason;
                last_error_ = reason_text(disc->reason);
                ESP_LOGW(kTag, "event: STA disconnected, reason=%d (%s)",
                         disc->reason, last_error_.c_str());
                wifi_mode_t mode = WIFI_MODE_NULL;
                bool ap_running = (esp_wifi_get_mode(&mode) == ESP_OK) &&
                                  ((mode & WIFI_MODE_AP) != 0);
                if (state_ == State::STA_CONNECTING && ap_running) {
                    // AP+STA mode: keep setup AP active and show the reason.
                    set_state(State::EmergencyAP);
                } else if (state_ == State::STA_CONNECTING ||
                           state_ == State::STA_CONNECTED) {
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
        connection_failures_ = 0;
        last_disconnect_reason_ = 0;
        last_error_.clear();
        // Save new credentials only after a confirmed IP (п.2).
        commit_credentials();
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

bool WiFiManager::save_sta_credentials(const char* ssid, const char* password) {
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
    sta_ip_.clear();
    pending_ssid_.clear();
    pending_password_.clear();
    last_error_.clear();
    connection_failures_ = 0;
    set_state(State::Unknown);

    ESP_LOGW(kTag, "reset_settings: settings cleared");
    return true;
}

} // namespace deye_hal
