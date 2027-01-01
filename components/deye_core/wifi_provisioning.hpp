#pragma once

#include <cstdint>

namespace deye_core {

// Константы автомата настройки Wi-Fi (AGENTS.md §7, один источник).
constexpr uint32_t kWifiStaConnectTimeoutMs = 60U * 1000U;  // 60 с на подключение
constexpr uint32_t kWifiBackgroundRetryMs   = 30U * 1000U;  // 30 с между фоновыми попытками
constexpr uint32_t kWifiApGraceMs           = 60U * 1000U;  // 60 с до гашения AP после онлайна

// Состояния автомата (AGENTS.md §7).
enum class WifiProvisioningState {
    NO_CREDENTIALS_AP,
    STA_CONNECTING,
    ONLINE,
    EMERGENCY_AP,
    AP_GRACE_AFTER_ONLINE,
};

// Команды для слоя HAL (ESP-IDF).
enum class WifiProvisioningCommand {
    NONE,
    START_AP,       // поднять точку доступа (APSTA)
    STOP_AP,        // погасить точку доступа
    CONNECT_STA,    // запустить подключение к сохранённой домашней сети
    DISCONNECT_STA, // остановить текущую попытку STA
};

// Чистый C++17 автомат Wi-Fi без ESP-IDF и системного времени.
// Время передаётся параметром tick(now_ms); команды возвращаются значением.
class WifiProvisioning {
public:
    WifiProvisioning() = default;

    // Инициализация: есть ли сохранённые credentials.
    void init(bool has_credentials, uint32_t now_ms);

    // События от HAL.
    void OnStaConnected(uint32_t now_ms);
    void OnStaDisconnected(uint32_t now_ms);
    void OnCredentialsSaved(uint32_t now_ms);
    void OnNoCredentials(uint32_t now_ms);  // сброс кнопкой BOOT

    // Вызывается периодически из главного цикла; возвращает одну команду HAL.
    WifiProvisioningCommand tick(uint32_t now_ms);

    WifiProvisioningState state() const { return state_; }
    bool ap_should_be_active() const;
    bool sta_attempt_in_progress() const;

private:
    WifiProvisioningState state_ = WifiProvisioningState::NO_CREDENTIALS_AP;
    uint32_t state_entered_ms_ = 0;
    uint32_t last_retry_ms_ = 0;
    bool ap_active_ = false;
    bool ap_start_pending_ = false;
    bool connect_pending_ = false;
    bool ap_stop_pending_ = false;
    bool disconnect_pending_ = false;

    void set_state(WifiProvisioningState s, uint32_t now_ms);
    WifiProvisioningCommand take_pending();
};

const char* wifi_provisioning_state_name(WifiProvisioningState s);

} // namespace deye_core
