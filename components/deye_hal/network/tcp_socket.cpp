#include "tcp_socket.hpp"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <cstring>

#include "esp_log.h"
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
    if (!host) {
        ESP_LOGE(kTag, "connect: null host");
        return false;
    }
    disconnect();  // close any previous socket

    struct sockaddr_in addr = {};
    if (!resolve_host(host, addr)) {
        ESP_LOGE(kTag, "connect: cannot resolve host=%s port=%u", host, port);
        return false;
    }
    addr.sin_port = htons(port);

    sockfd_ = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sockfd_ < 0) {
        ESP_LOGE(kTag, "connect: socket() failed errno=%d", errno);
        return false;
    }

    // Non-blocking connect with timeout via select.
    int flags = fcntl(sockfd_, F_GETFL, 0);
    fcntl(sockfd_, F_SETFL, flags | O_NONBLOCK);

    int rc = ::connect(sockfd_, reinterpret_cast<struct sockaddr*>(&addr),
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
    ssize_t sent = ::send(sockfd_, data, len, 0);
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
    // Update receive timeout per call.
    struct timeval rcv_tv;
    rcv_tv.tv_sec = timeout_ms / 1000;
    rcv_tv.tv_usec = (timeout_ms % 1000) * 1000;
    setsockopt(sockfd_, SOL_SOCKET, SO_RCVTIMEO, &rcv_tv, sizeof(rcv_tv));

    ssize_t n = ::recv(sockfd_, buf, len, 0);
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
        ::close(sockfd_);
        sockfd_ = -1;
    }
}

bool TcpSocket::resolve_host(const char* host, struct sockaddr_in& addr) const {
    addr.sin_family = AF_INET;
    // Try numeric IP first.
    if (inet_pton(AF_INET, host, &addr.sin_addr) == 1) {
        return true;
    }
    // DNS resolution via getaddrinfo.
    struct addrinfo hints = {};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    struct addrinfo* res = nullptr;
    int rc = getaddrinfo(host, nullptr, &hints, &res);
    if (rc != 0 || !res) {
        ESP_LOGE(kTag, "getaddrinfo(%s) failed: %s", host, gai_strerror(rc));
        return false;
    }
    addr = *reinterpret_cast<struct sockaddr_in*>(res->ai_addr);
    freeaddrinfo(res);
    return true;
}

}  // namespace deye_hal
