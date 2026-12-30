#include "session.hpp"

#include <sstream>
#include <iomanip>

#if defined(ESP_IDF_VERSION)
#include "esp_random.h"
#include "esp_timer.h"
#endif

namespace deye_web {

SessionManager& SessionManager::instance() {
    static SessionManager inst;
    return inst;
}

std::string SessionManager::generate_token() {
    // 32 random bytes -> 64 hex characters. esp_random() uses the hardware RNG.
    uint8_t bytes[32];
#if defined(ESP_IDF_VERSION)
    esp_fill_random(bytes, sizeof(bytes));
#else
    // Host test: use esp_random() directly (mocked in tests/host/mocks/mocks.cpp)
    for (size_t i = 0; i < sizeof(bytes); ++i) {
        bytes[i] = static_cast<uint8_t>(esp_random() & 0xFF);
    }
#endif
    std::stringstream ss;
    ss << std::hex << std::setfill('0');
    for (size_t i = 0; i < sizeof(bytes); ++i) {
        ss << std::setw(2) << static_cast<unsigned>(bytes[i]);
    }
    return ss.str();
}

std::string SessionManager::create_session(uint32_t ttl_seconds) {
    if (mutex_ == nullptr) {
        mutex_ = xSemaphoreCreateMutex();
        if (mutex_ == nullptr) {
            return "";
        }
    }

    if (xSemaphoreTake(mutex_, portMAX_DELAY) != pdTRUE) {
        return "";
    }

    // Удаляем истёкшие сессии перед созданием новой.
    uint32_t now_ms = static_cast<uint32_t>(esp_timer_get_time() / 1000ULL);
    for (auto it = sessions_.begin(); it != sessions_.end();) {
        if (now_ms >= it->second.expiry_ms) {
            it = sessions_.erase(it);
        } else {
            ++it;
        }
    }

    std::string token = generate_token();
    Session s;
    s.token = token;
    s.expiry_ms = now_ms + ttl_seconds * 1000ULL;
    sessions_.emplace(token, s);

    xSemaphoreGive(mutex_);
    return token;
}

bool SessionManager::validate(const std::string& token) {
    if (token.empty() || mutex_ == nullptr) {
        return false;
    }

    if (xSemaphoreTake(mutex_, portMAX_DELAY) != pdTRUE) {
        return false;
    }

    auto it = sessions_.find(token);
    if (it == sessions_.end()) {
        xSemaphoreGive(mutex_);
        return false;
    }

    uint32_t now_ms = static_cast<uint32_t>(esp_timer_get_time() / 1000ULL);
    if (now_ms >= it->second.expiry_ms) {
        sessions_.erase(it);
        xSemaphoreGive(mutex_);
        return false;
    }

    xSemaphoreGive(mutex_);
    return true;
}

void SessionManager::invalidate(const std::string& token) {
    if (token.empty() || mutex_ == nullptr) {
        return;
    }

    if (xSemaphoreTake(mutex_, portMAX_DELAY) != pdTRUE) {
        return;
    }

    sessions_.erase(token);
    xSemaphoreGive(mutex_);
}

bool SessionManager::has_any_session() const {
    if (mutex_ == nullptr) {
        return false;
    }

    if (xSemaphoreTake(mutex_, portMAX_DELAY) != pdTRUE) {
        return false;
    }

    bool has = !sessions_.empty();
    xSemaphoreGive(mutex_);
    return has;
}

void SessionManager::clear_all() {
    if (mutex_ == nullptr) {
        return;
    }

    if (xSemaphoreTake(mutex_, portMAX_DELAY) != pdTRUE) {
        return;
    }

    sessions_.clear();
    xSemaphoreGive(mutex_);
}

} // namespace deye_web
