#pragma once

#include <cstdint>
#include <string>
#include <functional>

#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"

namespace deye_hal {

// WiFiManager — управление Wi-Fi на ESP32-S3 (D10).
// Режимы:
//   - точка доступа DeyeHub-XXXX (WPA2-PSK, пароль kProvisioningApPassword)
//     только для первичной настройки;
//   - станция (STA) после сохранения домашней сети через веб-UI.
// После перехода в STA точка доступа гаснет (через 60 с Grace) и не
// поднимается повторно, пока не сбросить настройки кнопкой BOOT.
// ESP-IDF только, без бизнес-логики, без исключений.
class WiFiManager {
public:
    // Состояние Wi-Fi.
    enum class State {
        Unknown,
        Starting,          // инициализация стека
        AP,                // точка доступа активна (только первичная настройка)
        STA_CONNECTING,    // подключение к домашней сети
        STA_CONNECTED,     // подключено к домашней сети, есть IP
        STA_FAILED,        // не удалось подключиться к домашней сети
        EmergencyAP,       // аварийная точка доступа после неудачи STA
        APGraceAfterOnline,// точка доступа гаснет через 60 с после онлайна
        Stopped,
    };

    using StateCallback = void (*)(State state, void* user_data);

    WiFiManager();
    ~WiFiManager();

    // Инициализация (вызывается один раз при старте). Не создаёт AP/STA самостоятельно.
    bool init();

    // Поднять точку доступа DeyeHub-XXXX (WPA2-PSK, пароль kProvisioningApPassword)
    // для первичной настройки. SSID генерируется из MAC один раз и хранится в NVS.
    // Возвращает true при успехе.
    bool start_ap();

    // Подключиться к домашней сети (SSID + пароль из конфига).
    // Возвращает true, если процесс подключения начат.
    bool connect_sta(const char* ssid, const char* password);

    // Подготовить новые данные Wi-Fi без записи в NVS (п.2 задания).
    // Запись происходит только после получения IP (commit_credentials).
    void set_pending_credentials(const char* ssid, const char* password);

    // Сохранить ожидающие данные в NVS после успешного подключения.
    bool commit_credentials();

    // Начать/повторить подключение к домашней сети по сохранённым или
    // ожидающим данным, не выключая точку доступа (режим APSTA).
    bool connect_sta_with_saved();

    // Прервать текущую попытку STA (не выключая AP).
    void disconnect_sta();

    // Погасить только точку доступа, оставив STA-интерфейс работающим.
    bool stop_ap_only();

    // Статус для портала /api/ap.
    bool ap_active() const;
    const char* ap_ip() const;
    bool sta_connected() const { return state_ == State::STA_CONNECTED; }
    uint32_t connection_failures() const { return connection_failures_; }
    int last_disconnect_reason() const { return last_disconnect_reason_; }
    const char* last_error() const { return last_error_.c_str(); }

    // Отключить Wi-Fi (стоп AP и STA).
    void stop();

    // Текущее состояние.
    State state() const { return state_; }

    // SSID точки доступа (для печати в лог / отображения в UI).
    const char* ap_ssid() const { return ap_ssid_.c_str(); }

    // Пароль точки доступа (WPA2-PSK, только для первичной настройки).
    const char* ap_password() const { return kProvisioningApPassword; }

    // IP адрес станции (или пусто, если нет подключения).
    const char* sta_ip() const { return sta_ip_.c_str(); }

    // Установить callback на смену состояния.
    void set_state_callback(StateCallback cb, void* user_data);

    // Обработчик события Wi-Fi (вызывается из event loop).
    void on_event(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data);

    // Статический обработчик события Wi-Fi (для регистрации в ESP-IDF).
    static void static_event_handler(void* arg, esp_event_base_t event_base,
                                     int32_t event_id, void* event_data);

    // Сбросить настройки Wi-Fi и пароль веб-интерфейса (кнопка BOOT, 5 секунд).
    // Вызывается из main loop.
    bool reset_settings();

    // Загрузить сохранённые STA credentials (SSID + пароль).
    bool load_sta_credentials(std::string& ssid, std::string& password);

    // Сохранить STA credentials (вызывается из веб-API /api/wifi/station).
    bool save_sta_credentials(const char* ssid, const char* password);

    // Очистить STA credentials (сброс настроек).
    void clear_sta_credentials();

private:
    State state_ = State::Unknown;
    std::string ap_ssid_;
    std::string sta_ip_;
    std::string ap_ip_;
    std::string pending_ssid_;
    std::string pending_password_;
    std::string last_error_;
    uint32_t connection_failures_ = 0;
    int last_disconnect_reason_ = 0;
    esp_netif_t* ap_netif_ = nullptr;
    esp_netif_t* sta_netif_ = nullptr;
    StateCallback state_cb_ = nullptr;
    void* state_cb_user_ = nullptr;

    // Пароль точки доступа настройки (WPA2-PSK, D10, единственный одобренный
    // пароль по умолчанию; действует только до подключения домашней сети).
    static constexpr const char* kProvisioningApPassword = "12345678";

    // NVS keys for Wi-Fi credentials.
    static constexpr const char* kNsStaSsid = "wifi.sta_ssid";
    static constexpr const char* kNsStaPassKey = "wifi.sta_password";
    static constexpr const char* kNsApSsid = "wifi.ap_ssid";
    // Legacy key: removed on reset to erase a random AP password from older builds.
    static constexpr const char* kNsApPassKey = "wifi.ap_password";

    // Генерация SSID точки доступа: DeyeHub-XXXX (последние 2 байта MAC).
    std::string generate_ap_ssid();

    void set_state(State new_state);
    void notify_state();
    bool store_ap_credentials();
    bool load_ap_credentials();
    bool store_sta_credentials(const char* ssid, const char* password);
};

} // namespace deye_hal
