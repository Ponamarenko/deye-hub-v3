#include "wifi_provisioning.hpp"

namespace deye_core {

bool WifiProvisioning::ap_should_be_active() const {
    // HAL always runs APSTA while attempting STA, so AP stays active until
    // STOP_AP (60 s grace after online, AGENTS.md §7 and п.6).
    return state_ != WifiProvisioningState::ONLINE;
}

bool WifiProvisioning::sta_attempt_in_progress() const {
    return state_ == WifiProvisioningState::STA_CONNECTING;
}

void WifiProvisioning::set_state(WifiProvisioningState s, uint32_t now_ms) {
    state_ = s;
    state_entered_ms_ = now_ms;
    last_retry_ms_ = now_ms;
}

WifiProvisioningCommand WifiProvisioning::take_pending() {
    if (ap_stop_pending_) {
        ap_stop_pending_ = false;
        ap_active_ = false;
        return WifiProvisioningCommand::STOP_AP;
    }
    if (ap_start_pending_) {
        ap_start_pending_ = false;
        ap_active_ = true;
        return WifiProvisioningCommand::START_AP;
    }
    if (disconnect_pending_) {
        disconnect_pending_ = false;
        return WifiProvisioningCommand::DISCONNECT_STA;
    }
    if (connect_pending_) {
        connect_pending_ = false;
        return WifiProvisioningCommand::CONNECT_STA;
    }
    return WifiProvisioningCommand::NONE;
}

void WifiProvisioning::init(bool has_credentials, uint32_t now_ms) {
    if (has_credentials) {
        // Настройки есть, при загрузке: подключение до 60 с в APSTA;
        // AP гаснет через 60 с после успеха (п.6).
        set_state(WifiProvisioningState::STA_CONNECTING, now_ms);
        ap_active_ = true;
        ap_start_pending_ = true;
        connect_pending_ = true;
    } else {
        // Чистая плата, настроек нет: точка доступа сразу.
        set_state(WifiProvisioningState::NO_CREDENTIALS_AP, now_ms);
        ap_active_ = false;
        ap_start_pending_ = true;
    }
}

void WifiProvisioning::OnStaConnected(uint32_t now_ms) {
    if (ap_active_) {
        // Подключилась при работающей точке доступа: AP гаснет через 60 с.
        set_state(WifiProvisioningState::AP_GRACE_AFTER_ONLINE, now_ms);
    } else {
        set_state(WifiProvisioningState::ONLINE, now_ms);
    }
}

void WifiProvisioning::OnStaDisconnected(uint32_t now_ms) {
    if (state_ == WifiProvisioningState::ONLINE ||
        state_ == WifiProvisioningState::AP_GRACE_AFTER_ONLINE) {
        // Плата работала и потеряла сеть: переподключение 60 с, затем аварийная AP.
        set_state(WifiProvisioningState::STA_CONNECTING, now_ms);
        disconnect_pending_ = true;
        connect_pending_ = true;
    }
}

void WifiProvisioning::OnCredentialsSaved(uint32_t now_ms) {
    // Новые данные Wi-Fi сохранены: проба 60 с; не вышло — AP остаётся.
    set_state(WifiProvisioningState::STA_CONNECTING, now_ms);
    disconnect_pending_ = true;
    connect_pending_ = true;
}

void WifiProvisioning::OnNoCredentials(uint32_t now_ms) {
    // Сброс кнопкой BOOT: чистый старт, AP сразу.
    ap_stop_pending_ = ap_active_;
    set_state(WifiProvisioningState::NO_CREDENTIALS_AP, now_ms);
    ap_active_ = false;
    ap_start_pending_ = true;
    connect_pending_ = false;
}

WifiProvisioningCommand WifiProvisioning::tick(uint32_t now_ms) {
    const uint32_t elapsed = (now_ms >= state_entered_ms_)
                                 ? (now_ms - state_entered_ms_)
                                 : (0xFFFFFFFFU - state_entered_ms_ + now_ms);
    const uint32_t since_retry = (now_ms >= last_retry_ms_)
                                     ? (now_ms - last_retry_ms_)
                                     : (0xFFFFFFFFU - last_retry_ms_ + now_ms);

    switch (state_) {
        case WifiProvisioningState::NO_CREDENTIALS_AP:
            break;

        case WifiProvisioningState::STA_CONNECTING:
            if (elapsed >= kWifiStaConnectTimeoutMs) {
                // Не подключилась за 60 с: аварийная AP + фоновые попытки раз в 30 с.
                set_state(WifiProvisioningState::EMERGENCY_AP, now_ms);
                if (!ap_active_) ap_start_pending_ = true;
                connect_pending_ = true;
            }
            break;

        case WifiProvisioningState::EMERGENCY_AP:
            if (since_retry >= kWifiBackgroundRetryMs) {
                last_retry_ms_ = now_ms;
                connect_pending_ = true;
            }
            break;

        case WifiProvisioningState::AP_GRACE_AFTER_ONLINE:
            if (elapsed >= kWifiApGraceMs) {
                set_state(WifiProvisioningState::ONLINE, now_ms);
                ap_stop_pending_ = true;
            }
            break;

        case WifiProvisioningState::ONLINE:
            break;
    }
    return take_pending();
}

const char* wifi_provisioning_state_name(WifiProvisioningState s) {
    switch (s) {
        case WifiProvisioningState::NO_CREDENTIALS_AP: return "NO_CREDENTIALS_AP";
        case WifiProvisioningState::STA_CONNECTING: return "STA_CONNECTING";
        case WifiProvisioningState::ONLINE: return "ONLINE";
        case WifiProvisioningState::EMERGENCY_AP: return "EMERGENCY_AP";
        case WifiProvisioningState::AP_GRACE_AFTER_ONLINE: return "AP_GRACE_AFTER_ONLINE";
        default: return "unknown";
    }
}

} // namespace deye_core
