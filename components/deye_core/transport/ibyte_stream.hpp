#pragma once

#include <cstddef>
#include <cstdint>

namespace deye {

// IByteStream — абстрактный байтовый поток для отправки кадров.
// Чистый C++17, без ESP-IDF. Реализуется TCP-транспортом (deye_core/transport)
// и симулятором в тестах.
class IByteStream {
public:
    virtual ~IByteStream() = default;
    virtual bool write(const uint8_t* data, size_t len) = 0;
};

} // namespace deye
