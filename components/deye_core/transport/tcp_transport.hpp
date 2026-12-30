#pragma once

#include "ibyte_stream.hpp"
#include "transport.hpp"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace deye {

class ISocket;

// TCPTransport — реализация Transport поверх ISocket и IByteStream.
// Чистый C++17, без ESP-IDF и исключений в горячем пути.
// Также реализует IByteStream, чтобы SolarmanV5Link мог писать через set_stream().
class TCPTransport : public Transport, public IByteStream {
public:
    explicit TCPTransport(std::unique_ptr<ISocket> socket);
    ~TCPTransport() override = default;

    // Transport
    bool connect(const TransportConfig& config) override;
    bool disconnect() override;
    bool is_connected() const override;
    TransportStatus get_status() const override;

    bool send_request(const uint8_t* request, size_t len) override;
    bool send_request(const uint8_t* request, size_t len,
                      uint32_t timeout_ms) override;

    void set_data_callback(DataCallback callback, void* user_data = nullptr) override;
    void set_status_callback(StatusCallback callback, void* user_data = nullptr) override;

    void set_config(const TransportConfig& config) override;
    const TransportConfig& get_config() const override;

    uint32_t get_bytes_sent() const override;
    uint32_t get_bytes_received() const override;
    uint32_t get_requests_sent() const override;
    uint32_t get_requests_failed() const override;

    std::string get_status_string() const override;
    void reset_statistics() override;

    // IByteStream — для SolarmanV5Link::set_stream().
    bool write(const uint8_t* data, size_t len) override;

    // Получить последнюю ошибку.
    const std::string& last_error() const { return last_error_; }

private:
    std::unique_ptr<ISocket> socket_;
    TransportConfig config_;
    TransportStatus status_ = TransportStatus::Disconnected;

    DataCallback data_cb_ = nullptr;
    void* data_cb_user_ = nullptr;
    StatusCallback status_cb_ = nullptr;
    void* status_cb_user_ = nullptr;

    uint32_t bytes_sent_ = 0;
    uint32_t bytes_received_ = 0;
    uint32_t requests_sent_ = 0;
    uint32_t requests_failed_ = 0;

    std::string last_error_;

    void set_status(TransportStatus new_status);
    void notify_status(TransportStatus new_status, const char* message);
};

} // namespace deye
