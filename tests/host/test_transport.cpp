#include <gtest/gtest.h>
#include <memory>
#include <chrono>
#include "../../components/deye_core/transport/transport.hpp"
#include "../../components/deye_core/transport/transport_factory.hpp"

using namespace deye;

class TransportTest : public ::testing::Test {
protected:
    void SetUp() override {
        config_.host = "127.0.0.1";
        config_.port = 8899;
        config_.timeout = std::chrono::milliseconds(1000);
        config_.retry_interval = std::chrono::milliseconds(500);
        config_.max_retries = 3;
        config_.device_id = "test-device";
    }
    
    void TearDown() override {
        // Clean up any running transports
    }
    
    TransportConfig config_;
};

TEST_F(TransportTest, TransportFactoryCreateSolarmanV5) {
    auto transport = TransportFactory::create_transport(TransportType::SolarmanV5, config_);
    
    ASSERT_NE(transport, nullptr);
    EXPECT_EQ(transport->get_config().host, config_.host);
    EXPECT_EQ(transport->get_config().port, config_.port);
}

TEST_F(TransportTest, TransportFactoryCreateModbusRTU) {
    auto transport = TransportFactory::create_transport(TransportType::ModbusRTU, config_);
    
    ASSERT_NE(transport, nullptr);
    EXPECT_EQ(transport->get_config().host, config_.host);
    EXPECT_EQ(transport->get_config().port, config_.port);
}

TEST_F(TransportTest, GetAvailableTransports) {
    auto transports = TransportFactory::get_available_transports();
    
    EXPECT_FALSE(transports.empty());
    EXPECT_GT(transports.size(), 0);
    
    bool has_solarman = false;
    bool has_modbus = false;
    
    for (const auto& transport : transports) {
        if (transport.find("SolarmanV5") != std::string::npos) {
            has_solarman = true;
        }
        if (transport.find("ModbusRTU") != std::string::npos) {
            has_modbus = true;
        }
    }
    
    EXPECT_TRUE(has_solarman);
    EXPECT_TRUE(has_modbus);
}

TEST_F(TransportTest, GetTransportDescription) {
    std::string solarman_desc = TransportFactory::get_transport_description(TransportType::SolarmanV5);
    std::string modbus_desc = TransportFactory::get_transport_description(TransportType::ModbusRTU);
    
    EXPECT_FALSE(solarman_desc.empty());
    EXPECT_FALSE(modbus_desc.empty());
    EXPECT_TRUE(solarman_desc.find("Solarman") != std::string::npos);
    EXPECT_TRUE(modbus_desc.find("Modbus") != std::string::npos);
}

TEST_F(TransportTest, TransportStatusStrings) {
    auto transport = TransportFactory::create_transport(TransportType::SolarmanV5, config_);
    
    std::string status = transport->get_status_string();
    EXPECT_FALSE(status.empty());
    EXPECT_TRUE(status.find("Disconnected") != std::string::npos);
}

TEST_F(TransportTest, TransportStatistics) {
    auto transport = TransportFactory::create_transport(TransportType::SolarmanV5, config_);
    
    // Initial statistics should be zero
    EXPECT_EQ(transport->get_bytes_sent(), 0);
    EXPECT_EQ(transport->get_bytes_received(), 0);
    EXPECT_EQ(transport->get_requests_sent(), 0);
    EXPECT_EQ(transport->get_requests_failed(), 0);
    
    // Reset statistics
    transport->reset_statistics();
    
    // Should still be zero after reset
    EXPECT_EQ(transport->get_bytes_sent(), 0);
    EXPECT_EQ(transport->get_bytes_received(), 0);
    EXPECT_EQ(transport->get_requests_sent(), 0);
    EXPECT_EQ(transport->get_requests_failed(), 0);
}

TEST_F(TransportTest, TransportCallbacks) {
    auto transport = TransportFactory::create_transport(TransportType::SolarmanV5, config_);
    
    bool data_called = false;
    bool status_called = false;
    TransportStatus received_status;
    std::string received_message;
    
    transport->set_data_callback([&](const std::vector<uint8_t>& data) {
        data_called = true;
        EXPECT_FALSE(data.empty());
    });
    
    transport->set_status_callback([&](TransportStatus status, const std::string& message) {
        status_called = true;
        received_status = status;
        received_message = message;
    });
    
    // Try to connect (this will likely fail since there's no server)
    EXPECT_FALSE(transport->connect(config_));
    
    // Check callbacks were called
    EXPECT_TRUE(status_called);
    EXPECT_EQ(received_status, TransportStatus::Error);
    EXPECT_FALSE(received_message.empty());
}

TEST_F(TransportTest, TransportConfig) {
    auto transport = TransportFactory::create_transport(TransportType::SolarmanV5, config_);
    
    const TransportConfig& transport_config = transport->get_config();
    
    EXPECT_EQ(transport_config.host, config_.host);
    EXPECT_EQ(transport_config.port, config_.port);
    EXPECT_EQ(transport_config.timeout, config_.timeout);
    EXPECT_EQ(transport_config.retry_interval, config_.retry_interval);
    EXPECT_EQ(transport_config.max_retries, config_.max_retries);
    EXPECT_EQ(transport_config.device_id, config_.device_id);
    
    // Update config
    TransportConfig new_config = config_;
    new_config.host = "192.168.1.100";
    new_config.port = 9999;
    
    transport->set_config(new_config);
    
    const TransportConfig& updated_config = transport->get_config();
    EXPECT_EQ(updated_config.host, "192.168.1.100");
    EXPECT_EQ(updated_config.port, 9999);
}

TEST_F(TransportTest, TransportNotConnected) {
    auto transport = TransportFactory::create_transport(TransportType::SolarmanV5, config_);
    
    EXPECT_FALSE(transport->is_connected());
    EXPECT_EQ(transport->get_status(), TransportStatus::Disconnected);
    
    // Try to send request when not connected
    std::vector<uint8_t> request = {0x01, 0x02, 0x03};
    TransportResult result = transport->send_request(request);
    
    EXPECT_FALSE(result.success);
    EXPECT_FALSE(result.error_message.empty());
}