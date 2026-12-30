#include "tcp_transport.hpp"
#include "isocket.hpp"

#include <cstring>

namespace deye {

TCPTransport::TCPTransport(std::unique_ptr<ISocket> socket)
    : socket_(std::move(socket)) {
    last_error_.clear();
}

bool TCPTransport::connect(const TransportConfig& config) {
    config_ = config;
    status_ = TransportStatus::Connecting;
    notify_status(TransportStatus::Connecting, "connecting");

    if (!socket_) {
        last_error_ = "no socket";
        set_status(TransportStatus::Error);
        notify_status(TransportStatus::Error, "no socket");
        return false;
    }

    if (!socket_->connect(config.host.c_str(), config.port, config.timeout_ms)) {
        last_error_ = "socket connect failed";
        set_status(TransportStatus::Error);
        notify_status(TransportStatus::Error, "socket connect failed");
        return false;
    }

    status_ = TransportStatus::Connected;
    notify_status(TransportStatus::Connected, "connected");
    return true;
}

bool TCPTransport::disconnect() {
    if (socket_) {
        socket_->disconnect();
    }
    set_status(TransportStatus::Disconnected);
    notify_status(TransportStatus::Disconnected, "disconnected");
    return true;
}

bool TCPTransport::is_connected() const {
    return socket_ && socket_->is_connected();
}

TransportStatus TCPTransport::get_status() const {
    return status_;
}

bool TCPTransport::send_request(const uint8_t* request, size_t len) {
    return send_request(request, len, config_.timeout_ms);
}

bool TCPTransport::send_request(const uint8_t* request, size_t len,
                                uint32_t timeout_ms) {
    (void)timeout_ms;  // ISocket::send is blocking; per-call timeout not exposed yet.
    if (!request || len == 0) {
        last_error_ = "empty request";
        ++requests_failed_;
        return false;
    }
    if (!is_connected()) {
        last_error_ = "not connected";
        ++requests_failed_;
        return false;
    }
    if (!socket_->send(request, len)) {
        last_error_ = "socket send failed";
        set_status(TransportStatus::Error);
        notify_status(TransportStatus::Error, "socket send failed");
        ++requests_failed_;
        return false;
    }
    bytes_sent_ += static_cast<uint32_t>(len);
    ++requests_sent_;
    last_error_.clear();
    return true;
}

void TCPTransport::set_data_callback(DataCallback callback, void* user_data) {
    data_cb_ = callback;
    data_cb_user_ = user_data;
}

void TCPTransport::set_status_callback(StatusCallback callback, void* user_data) {
    status_cb_ = callback;
    status_cb_user_ = user_data;
}

void TCPTransport::set_config(const TransportConfig& config) {
    config_ = config;
}

const TransportConfig& TCPTransport::get_config() const {
    return config_;
}

uint32_t TCPTransport::get_bytes_sent() const {
    return bytes_sent_;
}

uint32_t TCPTransport::get_bytes_received() const {
    return bytes_received_;
}

uint32_t TCPTransport::get_requests_sent() const {
    return requests_sent_;
}

uint32_t TCPTransport::get_requests_failed() const {
    return requests_failed_;
}

std::string TCPTransport::get_status_string() const {
    switch (status_) {
        case TransportStatus::Disconnected: return "disconnected";
        case TransportStatus::Connecting: return "connecting";
        case TransportStatus::Connected: return "connected";
        case TransportStatus::Error: return "error";
    }
    return "unknown";
}

void TCPTransport::reset_statistics() {
    bytes_sent_ = 0;
    bytes_received_ = 0;
    requests_sent_ = 0;
    requests_failed_ = 0;
    last_error_.clear();
}

bool TCPTransport::write(const uint8_t* data, size_t len) {
    // IByteStream — используется SolarmanV5Link. Если нет соединения, пробуем
    // соединиться заново один раз (холодный старт), затем отправляем.
    if (!is_connected()) {
        if (!connect(config_)) {
            last_error_ = "write: not connected";
            return false;
        }
    }
    return send_request(data, len);
}

void TCPTransport::set_status(TransportStatus new_status) {
    status_ = new_status;
}

void TCPTransport::notify_status(TransportStatus new_status, const char* message) {
    if (status_cb_) {
        status_cb_(new_status, message, status_cb_user_);
    }
}

} // namespace deye
