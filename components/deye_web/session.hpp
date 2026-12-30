#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_system.h"

namespace deye_web {

// SessionManager — управление сессиями веб-интерфейса.
// Генерирует случайные токены сессии через esp_random(), хранит их с истечением.
// Потокобезопасно (FreeRTOS мьютекс).
class SessionManager {
public:
    static SessionManager& instance();

    // Создать новую сессию. Возвращает токен (hex-строка) или пустую строку при ошибке.
    std::string create_session(uint32_t ttl_seconds = 3600);

    // Проверить токен сессии. true = валиден и не истёк.
    bool validate(const std::string& token) const;

    // Инвалидировать токен (выход).
    void invalidate(const std::string& token);

    // Есть ли хотя бы одна активная сессия (пароль был установлен хоть раз).
    bool has_any_session() const;

    // Очистить все сессии (например, при сбросе настроек).
    void clear_all();

private:
    SessionManager() = default;
    ~SessionManager() = default;

    struct Session {
        std::string token;
        uint32_t expiry_ms;  // абсолютное время истечения, мс с момента загрузки
    };

    std::string generate_token();

    mutable SemaphoreHandle_t mutex_ = nullptr;
    std::unordered_map<std::string, Session> sessions_;
};

} // namespace deye_web
