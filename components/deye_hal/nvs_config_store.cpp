#include "nvs_config_store.hpp"

#include <cstring>
#include <nvs.h>
#include <nvs_handle.hpp>
#include <nvs_flash.h>

namespace deye_hal {

NvsConfigStore::NvsConfigStore() : initialized_(false) {}

NvsConfigStore::~NvsConfigStore() {
    // NVS handles are opened and closed per operation; nothing to close here.
}

bool NvsConfigStore::init() {
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        // Раздел NVS требует форматирования — это допустимо при первом запуске.
        err = nvs_flash_erase();
        if (err != ESP_OK) {
            return false;
        }
        err = nvs_flash_init();
    }
    initialized_ = (err == ESP_OK);
    return initialized_;
}

esp_err_t NvsConfigStore::open_rw(nvs_handle_t* handle) const {
    return nvs_open(kNamespace, NVS_READWRITE, handle);
}

esp_err_t NvsConfigStore::open_ro(nvs_handle_t* handle) const {
    return nvs_open(kNamespace, NVS_READONLY, handle);
}

bool NvsConfigStore::get(const std::string& key, std::string& value) const {
    if (!initialized_) {
        return false;
    }
    nvs_handle_t handle = 0;
    esp_err_t err = open_ro(&handle);
    if (err != ESP_OK) {
        return false;
    }
    size_t required_size = 0;
    err = nvs_get_str(handle, key.c_str(), nullptr, &required_size);
    if (err != ESP_OK) {
        nvs_close(handle);
        return false;
    }
    if (required_size == 0) {
        nvs_close(handle);
        return false;
    }
    std::string buffer;
    buffer.resize(required_size);
    err = nvs_get_str(handle, key.c_str(), buffer.data(), &required_size);
    nvs_close(handle);
    if (err != ESP_OK) {
        return false;
    }
    // required_size включает завершающий ноль; отрезаем его.
    value.assign(buffer.data(), required_size - 1);
    return true;
}

bool NvsConfigStore::set(const std::string& key, const std::string& value) {
    if (!initialized_) {
        return false;
    }
    nvs_handle_t handle = 0;
    esp_err_t err = open_rw(&handle);
    if (err != ESP_OK) {
        return false;
    }
    err = nvs_set_str(handle, key.c_str(), value.c_str());
    if (err == ESP_OK) {
        err = nvs_commit(handle);
    }
    nvs_close(handle);
    return err == ESP_OK;
}

bool NvsConfigStore::remove(const std::string& key) {
    if (!initialized_) {
        return false;
    }
    nvs_handle_t handle = 0;
    esp_err_t err = open_rw(&handle);
    if (err != ESP_OK) {
        return false;
    }
    err = nvs_erase_key(handle, key.c_str());
    if (err == ESP_OK) {
        err = nvs_commit(handle);
    }
    nvs_close(handle);
    return err == ESP_OK;
}

std::vector<std::string> NvsConfigStore::keys() const {
    std::vector<std::string> result;
    if (!initialized_) {
        return result;
    }
    nvs_handle_t handle = 0;
    esp_err_t err = open_ro(&handle);
    if (err != ESP_OK) {
        return result;
    }
    nvs_iterator_t it = nullptr;
    err = nvs_entry_find(kNamespace, nullptr, NVS_TYPE_STR, &it);
    while (err == ESP_OK && it != nullptr) {
        nvs_entry_info_t info;
        nvs_entry_info(it, &info);
        result.emplace_back(info.key);
        err = nvs_entry_next(&it);
    }
    nvs_release_iterator(it);
    nvs_close(handle);
    return result;
}

bool NvsConfigStore::contains(const std::string& key) const {
    std::string value;
    return get(key, value);
}

} // namespace deye_hal
