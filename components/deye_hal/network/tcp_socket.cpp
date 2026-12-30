#include "tcp_socket.hpp"

#include <cstring>

#include "esp_log.h"
#include "lwip/err.h"
#include "lwip/inet.h"
#include "lwip/netdb.h"
#include "lwip/sockets.h"

namespace deye_hal {

namespace {
constexpr const char* kTag = "tcp_socket";
}  // namespace

TcpSocket::TcpSocket() : sockfd_(-1), connected_(false) {}

TcpSocket::~TcpSocket() {
    disconnect();
}

bool TcpSocket::connect(const char* host, uint16_t port, uint32_t timeout_ms) {
    if (!host || host[0] == '\0') {
        ESP_LOGE(kTag, "connect: empty host");
        return false;
    }
    disconnect();

    uint32_t ipv4 = 0;
    if (!resolve_host(host, ipv4)) {
        ESP_LOGE(kTag, "connect: cannot resolve host=%s port=%u", host, port);
        return false;
    }

    struct ::sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = ipv4;

    sockfd_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sockfd_ < 0) {
        ESP_LOGE(kTag, "connect: socket() failed errno=%d", errno);
        return false;
    }

    // Non-blocking connect with timeout via select.
    int flags = fcntl(sockfd_, F_GETFL, 0);
    fcntl(sockfd_, F_SETFL, flags | O_NONBLOCK);

    int rc = lwip_connect(sockfd_, reinterpret_cast<struct ::sockaddr*>(&addr),
                          sizeof(addr));
    if (rc < 0 && errno != EINPROGRESS) {
        ESP_LOGE(kTag, "connect: connect() failed errno=%d", errno);
        close_socket();
        return false;
    }

    if (rc < 0) {  // EINPROGRESS — wait for connection to complete
        fd_set wfds;
        FD_ZERO(&wfds);
        FD_SET(sockfd_, &wfds);

        struct timeval tv;
        tv.tv_sec = timeout_ms / 1000;
        tv.tv_usec = (timeout_ms % 1000) * 1000;

        rc = select(sockfd_ + 1, nullptr, &wfds, nullptr, &tv);
        if (rc <= 0) {
            ESP_LOGE(kTag, "connect: select timed out or error rc=%d errno=%d",
                     rc, errno);
            close_socket();
            return false;
        }

        int so_error = 0;
        socklen_t len = sizeof(so_error);
        getsockopt(sockfd_, SOL_SOCKET, SO_ERROR, &so_error, &len);
        if (so_error != 0) {
            ESP_LOGE(kTag, "connect: SO_ERROR=%d", so_error);
            close_socket();
            return false;
        }
    }

    // Restore blocking mode with receive timeout.
    fcntl(sockfd_, F_SETFL, flags & ~O_NONBLOCK);

    struct timeval rcv_tv;
    rcv_tv.tv_sec = timeout_ms / 1000;
    rcv_tv.tv_usec = (timeout_ms % 1000) * 1000;
    setsockopt(sockfd_, SOL_SOCKET, SO_RCVTIMEO, &rcv_tv, sizeof(rcv_tv));

    connected_ = true;
    ESP_LOGI(kTag, "connected to %s:%u", host, port);
    return true;
}

bool TcpSocket::send(const uint8_t* data, size_t len) {
    if (!connected_ || sockfd_ < 0 || !data || len == 0) {
        return false;
    }
    ssize_t sent = lwip_send(sockfd_, data, len, 0);
    if (sent < 0) {
        ESP_LOGE(kTag, "send() failed errno=%d", errno);
        connected_ = false;
        return false;
    }
    return static_cast<size_t>(sent) == len;
}

int TcpSocket::recv(uint8_t* buf, size_t len, uint32_t timeout_ms) {
    if (!connected_ || sockfd_ < 0 || !buf || len == 0) {
        return -1;
    }
    struct timeval rcv_tv;
    rcv_tv.tv_sec = timeout_ms / 1000;
    rcv_tv.tv_usec = (timeout_ms % 1000) * 1000;
    setsockopt(sockfd_, SOL_SOCKET, SO_RCVTIMEO, &rcv_tv, sizeof(rcv_tv));

    ssize_t n = lwip_recv(sockfd_, buf, len, 0);
    if (n < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) {
            return 0;  // timeout — treat as no data, not fatal
        }
        ESP_LOGE(kTag, "recv() failed errno=%d", errno);
        connected_ = false;
        return -1;
    }
    if (n == 0) {
        connected_ = false;  // peer closed
        return 0;
    }
    return static_cast<int>(n);
}

void TcpSocket::disconnect() {
    close_socket();
    connected_ = false;
}

bool TcpSocket::is_connected() const {
    return connected_ && sockfd_ >= 0;
}

void TcpSocket::close_socket() {
    if (sockfd_ >= 0) {
        lwip_close(sockfd_);
        sockfd_ = -1;
    }
}

bool TcpSocket::resolve_host(const char* host, uint32_t& ipv4_net_order) const {
    // Try numeric IP first.
    ip4_addr_t parsed = {};
    if (ip4addr_aton(host, &parsed)) {
        ipv4_net_order = parsed.addr;
        return true;
    }
    // DNS resolution via lwIP getaddrinfo.
    struct ::addrinfo hints = {};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    struct ::addrinfo* res = nullptr;
    int rc = lwip_getaddrinfo(host, nullptr, &hints, &res);
    if (rc != 0 || !res) {
        ESP_LOGE(kTag, "getaddrinfo(%s) failed: %d", host, rc);
        return false;
    }
    auto* sin = reinterpret_cast<struct ::sockaddr_in*>(res->ai_addr);
    ipv4_net_order = sin->sin_addr.s_addr;
    lwip_freeaddrinfo(res);
    return true;
}

}  // namespace deye_hal
