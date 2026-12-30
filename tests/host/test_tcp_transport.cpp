#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "ibyte_stream.hpp"
#include "isocket.hpp"
#include "tcp_transport.hpp"

using namespace deye;

// Mock ISocket for host tests.
class MockSocket : public ISocket {
public:
    std::vector<uint8_t> sent_;
    std::vector<uint8_t> rx_data_;
    size_t rx_index_ = 0;
    bool connected_ = false;
    bool fail_connect_ = false;
    bool fail_send_ = false;

    bool connect(const char* /*host*/, uint16_t /*port*/,
                 uint32_t /*timeout_ms*/) override {
        if (fail_connect_) return false;
        connected_ = true;
        return true;
    }
    bool send(const uint8_t* data, size_t len) override {
        if (fail_send_) return false;
        sent_.insert(sent_.end(), data, data + len);
        return true;
    }
    int recv(uint8_t* /*buf*/, size_t /*len*/,
             uint32_t /*timeout_ms*/) override {
        if (rx_index_ < rx_data_.size()) {
            (void)rx_data_[rx_index_++];
            return 1;
        }
        return 0;
    }
    void disconnect() override { connected_ = false; }
    bool is_connected() const override { return connected_; }
};

class TcpTransportTest : public ::testing::Test {
protected:
    MockSocket* socket_ = nullptr;
    std::unique_ptr<TCPTransport> transport_;

    void make_transport(bool fail_connect = false) {
        auto sock = std::make_unique<MockSocket>();
        sock->fail_connect_ = fail_connect;
        socket_ = sock.get();
        transport_ = std::make_unique<TCPTransport>(std::move(sock));
    }
};

TEST_F(TcpTransportTest, ConnectAndDisconnect) {
    make_transport();
    TransportConfig cfg{"127.0.0.1", 8899, 1000, 1000, 3, "dev"};
    ASSERT_TRUE(transport_->connect(cfg));
    EXPECT_TRUE(transport_->is_connected());
    EXPECT_EQ(transport_->get_status(), TransportStatus::Connected);
    EXPECT_EQ(transport_->get_status_string(), "connected");

    EXPECT_TRUE(transport_->disconnect());
    EXPECT_FALSE(transport_->is_connected());
    EXPECT_EQ(transport_->get_status(), TransportStatus::Disconnected);
}

TEST_F(TcpTransportTest, ConnectFails) {
    make_transport(true);
    TransportConfig cfg{"127.0.0.1", 8899, 1000, 1000, 3, "dev"};
    EXPECT_FALSE(transport_->connect(cfg));
    EXPECT_FALSE(transport_->is_connected());
    EXPECT_EQ(transport_->get_status(), TransportStatus::Error);
}

TEST_F(TcpTransportTest, SendRequest) {
    make_transport();
    TransportConfig cfg{"127.0.0.1", 8899, 1000, 1000, 3, "dev"};
    ASSERT_TRUE(transport_->connect(cfg));

    const uint8_t req[] = {0x01, 0x02, 0x03};
    EXPECT_TRUE(transport_->send_request(req, sizeof(req)));
    EXPECT_EQ(transport_->get_requests_sent(), 1u);
    EXPECT_EQ(transport_->get_bytes_sent(), 3u);

    ASSERT_EQ(socket_->sent_.size(), sizeof(req));
    EXPECT_EQ(socket_->sent_[0], 0x01);
}

TEST_F(TcpTransportTest, SendWhenNotConnected) {
    make_transport();
    const uint8_t req[] = {0x01};
    EXPECT_FALSE(transport_->send_request(req, sizeof(req)));
    EXPECT_EQ(transport_->get_requests_failed(), 1u);
}

TEST_F(TcpTransportTest, WriteViaIByteStream) {
    make_transport();
    TransportConfig cfg{"127.0.0.1", 8899, 1000, 1000, 3, "dev"};
    ASSERT_TRUE(transport_->connect(cfg));

    const uint8_t data[] = {0xAA, 0xBB};
    EXPECT_TRUE(transport_->write(data, sizeof(data)));
    EXPECT_EQ(socket_->sent_.size(), 2u);
    EXPECT_EQ(socket_->sent_[0], 0xAA);
}

TEST_F(TcpTransportTest, StatisticsAndReset) {
    make_transport();
    TransportConfig cfg{"127.0.0.1", 8899, 1000, 1000, 3, "dev"};
    ASSERT_TRUE(transport_->connect(cfg));
    const uint8_t req[] = {0x01};
    transport_->send_request(req, sizeof(req));
    EXPECT_EQ(transport_->get_requests_sent(), 1u);
    transport_->reset_statistics();
    EXPECT_EQ(transport_->get_requests_sent(), 0u);
    EXPECT_EQ(transport_->get_bytes_sent(), 0u);
}
