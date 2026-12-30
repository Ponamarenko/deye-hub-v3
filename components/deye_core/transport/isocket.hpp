#pragma once

#include <cstddef>
#include <cstdint>

namespace deye {

// ISocket — абстрактный блочный сокет (чистый C++17, без ESP-IDF).
// Реализация платформенно-специфична (lwIP в deye_hal).
class ISocket {
public:
    virtual ~ISocket() = default;

    // Подключиться к хосту. true при успехе.
    virtual bool connect(const char* host, uint16_t port, uint32_t timeout_ms) = 0;

    // Отправить данные. true при успехе.
    virtual bool send(const uint8_t* data, size_t len) = 0;

    // Получить данные.
    // Возвращает: >0 = количество прочитанных байт, 0 = соединение закрыто, <0 = ошибка.
    // timeout_ms = 0 — неблокирующий опрос (вернёт сразу).
    virtual int recv(uint8_t* buf, size_t len, uint32_t timeout_ms) = 0;

    // Отключиться.
    virtual void disconnect() = 0;

    // Состояние соединения.
    virtual bool is_connected() const = 0;
};

} // namespace deye
