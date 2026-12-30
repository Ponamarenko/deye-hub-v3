#pragma once

#include <cstdint>
#include <string>
#include <functional>

#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"

namespace deye_hal {

// WiFiManager — управление Wi-Fi на ESP32-S3.
// Режимы: точка доступа (AP) при первом запуске / при потере домашней сети,
// и станция (STA) после настройки домашней сети через веб-UI.
// ESP-IDF только, без бизнес-логики, без исключений.
class WiFiManager {
public:
    // Состояние Wi-Fi.
    enum class State {
        Unknown,
        Starting,          // инициализация стека
        AP,                // точка доступа активна (домашняя сеть не настроена или недоступна)
        STA_CONNECTING,    // подключение к домашней сети
        STA_CONNECTED,     // подключено к домашней сети, есть IP
        STA_FAILED,        // не удалось подключиться к домашней сети
        Stopped,
    };

    using StateCallback = void (*)(State state, void* user_data);

    WiFiManager();
    ~WiFiManager();

    // Инициализация (вызывается один раз при старте). Не создаёт AP/STA самостоятельно.
    bool init();

    // Поднять точку доступа DeyeHub-XXXX со случайным паролем (не короче 10 символов).
    // Пароль генерируется один раз, хранится в NVS (через config_store) и печатается в лог.
    // Возвращает true при успехе.
    bool start_ap();

    // Подключиться к домашней сети (SSID + пароль из конфига).
    // Возвращает true, если процесс подключения начат.
    bool connect_sta(const char* ssid, const char* password);

    // Отключить Wi-Fi (стоп AP и STA).
    void stop();

    // Текущее состояние.
    State state() const { return state_; }

    // SSID точки доступа (для печати в лог / отображения в UI).
    const char* ap_ssid() const { return ap_ssid_.c_str(); }

    // Пароль точки доступа (печатается в лог при первом создании AP).
    const char* ap_password() const { return ap_password_.c_str(); }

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

private:
    State state_ = State::Unknown;
    std::string ap_ssid_;
    std::string ap_password_;
    std::string sta_ip_;
    esp_netif_t* ap_netif_ = nullptr;
    esp_netif_t* sta_netif_ = nullptr;
    StateCallback state_cb_ = nullptr;
    void* state_cb_user_ = nullptr;

    // Генерация SSID точки доступа: DeyeHub-XXXX (последние 2 байта MAC).
    std::string generate_ap_ssid();

    // Генерация случайного пароля AP (не короче 10 символов).
    std::string generate_ap_password();

    void set_state(State new_state);
    void notify_state();
    bool store_ap_credentials();
    bool load_ap_credentials();
    bool store_sta_credentials(const char* ssid, const char* password);
    void clear_sta_credentials();
};

} // namespace deye_hal
