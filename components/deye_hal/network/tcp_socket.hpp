#pragma once

#include "isocket.hpp"
#include <cstddef>
#include <cstdint>
#include <string>

namespace deye_hal {

// TcpSocket — реализация ISocket поверх lwIP (ESP-IDF).
// ESP-IDF only, без бизнес-логики и исключений.
class TcpSocket : public deye::ISocket {
public:
    TcpSocket();
    ~TcpSocket() override;

    bool connect(const char* host, uint16_t port, uint32_t timeout_ms) override;
    bool send(const uint8_t* data, size_t len) override;
    int recv(uint8_t* buf, size_t len, uint32_t timeout_ms) override;
    void disconnect() override;
    bool is_connected() const override;

private:
    int sockfd_ = -1;
    bool connected_ = false;

    void close_socket();
    // IPv4 address in network byte order (matches in_addr::s_addr).
    bool resolve_host(const char* host, uint32_t& ipv4_net_order) const;
};

} // namespace deye_hal
