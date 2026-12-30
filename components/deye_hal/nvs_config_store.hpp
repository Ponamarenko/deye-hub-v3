#pragma once

#include "config.hpp"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <nvs.h>
#include <nvs_flash.h>

namespace deye_hal {

// NvsConfigStore — реализация deye_config::IConfigStore поверх ESP-IDF NVS.
// Хранит пары ключ->строку в разделе nvs. ESP-IDF только, без бизнес-логики.
// Без исключений, без std::mutex (один поток HAL).
class NvsConfigStore : public deye_config::IConfigStore {
public:
    NvsConfigStore();
    ~NvsConfigStore() override;

    // Инициализировать раздел NVS (вызывается один раз при старте платформы).
    // Возвращает true при успехе.
    bool init();

    bool get(const std::string& key, std::string& value) const override;
    bool set(const std::string& key, const std::string& value) override;
    bool remove(const std::string& key) override;
    std::vector<std::string> keys() const override;
    bool contains(const std::string& key) const override;

private:
    static constexpr const char* kNamespace = "deye_config";

    // Открыть NVS handle в режиме чтения/записи. Вызывающий должен закрыть
    // через nvs_close. Возвращает ESP_OK при успехе.
    esp_err_t open_rw(nvs_handle_t* handle) const;
    esp_err_t open_ro(nvs_handle_t* handle) const;

    bool initialized_ = false;
};

} // namespace deye_hal
