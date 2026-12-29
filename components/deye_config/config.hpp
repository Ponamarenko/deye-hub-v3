#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace deye_config {

// IConfigStore — інтерфейс сховища конфігурації «ключ -> рядок».
// Без виключень, без std::mutex (один потік HAL), без хардкодованих паролів
// (AGENTS.md §2.8). Платформове сховище (NVS) реалізується в deye_hal.
class IConfigStore {
public:
    virtual ~IConfigStore() = default;

    // Отримати значення за ключем. false, якщо ключа немає.
    virtual bool get(const std::string& key, std::string& value) const = 0;

    // Зберегти значення за ключем.
    virtual bool set(const std::string& key, const std::string& value) = 0;

    // Видалити ключ. false, якщо ключа немає.
    virtual bool remove(const std::string& key) = 0;

    // Список ключів.
    virtual std::vector<std::string> keys() const = 0;

    // Чи існує ключ.
    virtual bool contains(const std::string& key) const = 0;
};

// InMemoryConfigStore — реалізація в пам'яті (для тестів та як fallback).
class InMemoryConfigStore : public IConfigStore {
public:
    InMemoryConfigStore() = default;

    bool get(const std::string& key, std::string& value) const override;
    bool set(const std::string& key, const std::string& value) override;
    bool remove(const std::string& key) override;
    std::vector<std::string> keys() const override;
    bool contains(const std::string& key) const override;

    void clear();

private:
    std::unordered_map<std::string, std::string> store_;
};

} // namespace deye_config
