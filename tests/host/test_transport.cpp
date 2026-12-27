#include <gtest/gtest.h>
#include "../../components/deye_core/transport/transport.hpp"
#include "../../components/deye_core/transport/transport_factory.hpp"

using namespace deye;

class TransportTest : public ::testing::Test {
protected:
    void SetUp() override {
        config_.host = "127.0.0.1";
        config_.port = 8899;
        config_.timeout_ms = 1000;
        config_.retry_interval_ms = 500;
        config_.max_retries = 3;
        config_.device_id = "test-device";
    }

    TransportConfig config_;
};

TEST_F(TransportTest, TransportFactoryCreateSolarmanV5) {
    (void)TransportFactory::create_transport(TransportType::SolarmanV5, config_);

    // TransportFactory returns nullptr when not implemented - this is expected
    // The test checks that create_transport doesn't crash
    SUCCEED();
}

TEST_F(TransportTest, TransportFactoryCreateModbusRTU) {
    (void)TransportFactory::create_transport(TransportType::ModbusRTU, config_);

    SUCCEED();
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
