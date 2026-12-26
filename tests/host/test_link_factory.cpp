#include <gtest/gtest.h>
#include "../../components/deye_core/link/link_factory.hpp"
#include "../../components/deye_core/link/link_fsm.hpp"
#include <memory>

using namespace deye;

class LinkFactoryTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Test data
        valid_types = {"solarman_v5", "modbus_rtu", "modbus_tcp", "bluetooth", "http", "websocket"};
        reserved_types = {"modbus_rtu", "modbus_tcp", "bluetooth", "http", "websocket"};
    }
    
    std::vector<std::string> valid_types;
    std::vector<std::string> reserved_types;
};

TEST_F(LinkFactoryTest, CreateSolarmanV5Link) {
    auto link = LinkFactory::create_link(LinkType::SolarmanV5);
    
    ASSERT_NE(link, nullptr);
    EXPECT_EQ(link->get_current_state(), LinkState::Disconnected);
}

TEST_F(LinkFactoryTest, CreateSolarmanV5LinkByName) {
    auto link = LinkFactory::create_link("solarman_v5");
    
    ASSERT_NE(link, nullptr);
    EXPECT_EQ(link->get_current_state(), LinkState::Disconnected);
}

TEST_F(LinkFactoryTest, CreateReservedLinksThrowError) {
    for (const auto& type_name : reserved_types) {
        EXPECT_THROW({
            auto link = LinkFactory::create_link(type_name);
        }, std::invalid_argument);
    }
}

TEST_F(LinkFactoryTest, CreateReservedLinksByEnumThrowError) {
    EXPECT_THROW({
        auto link = LinkFactory::create_link(LinkType::ModbusRTU);
    }, std::invalid_argument);
    
    EXPECT_THROW({
        auto link = LinkFactory::create_link(LinkType::ModbusTCP);
    }, std::invalid_argument);
    
    EXPECT_THROW({
        auto link = LinkFactory::create_link(LinkType::Bluetooth);
    }, std::invalid_argument);
    
    EXPECT_THROW({
        auto link = LinkFactory::create_link(LinkType::HTTP);
    }, std::invalid_argument);
    
    EXPECT_THROW({
        auto link = LinkFactory::create_link(LinkType::WebSocket);
    }, std::invalid_argument);
}

TEST_F(LinkFactoryTest, GetAvailableLinkTypes) {
    auto types = LinkFactory::get_available_link_types();
    
    EXPECT_EQ(types.size(), 6);
    bool found = false;
    for (const auto& type : types) {
        if (type.find("solarman_v5 - Solarman V5 protocol link") != std::string::npos) {
            found = true;
            break;
        }
    }
    EXPECT_TRUE(found);
}

TEST_F(LinkFactoryTest, GetLinkTypeDescriptions) {
    EXPECT_EQ(LinkFactory::get_link_type_description(LinkType::SolarmanV5), 
        "Solarman V5 protocol link for Dye Hub communication");
    EXPECT_EQ(LinkFactory::get_link_type_description(LinkType::ModbusRTU), 
        "Modbus RTU protocol link (reserved for future implementation)");
}

TEST_F(LinkFactoryTest, IsLinkTypeSupported) {
    EXPECT_TRUE(LinkFactory::is_link_type_supported(LinkType::SolarmanV5));
    EXPECT_FALSE(LinkFactory::is_link_type_supported(LinkType::ModbusRTU));
    EXPECT_FALSE(LinkFactory::is_link_type_supported(LinkType::ModbusTCP));
}

TEST_F(LinkFactoryTest, InvalidLinkType_Throws) {
    EXPECT_THROW({
        auto link = LinkFactory::create_link("invalid_type");
    }, std::invalid_argument);
}

TEST_F(LinkFactoryTest, ErrorMessages) {
    try {
        auto link = LinkFactory::create_link("modbus_rtu");
        FAIL() << "Expected std::invalid_argument";
    } catch (const std::invalid_argument& e) {
        EXPECT_EQ(std::string(e.what()), 
            "Link type 'ModbusRTU' is reserved for future implementation and not currently supported.");
    }
    
    try {
        auto link = LinkFactory::create_link(LinkType::Bluetooth);
        FAIL() << "Expected std::invalid_argument";
    } catch (const std::invalid_argument& e) {
        EXPECT_EQ(std::string(e.what()), 
            "Link type 'Bluetooth' is reserved for future implementation and not currently supported.");
    }
}

// Contract test for ILink interface compliance
TEST_F(LinkFactoryTest, LinkInterfaceContract) {
    auto link = LinkFactory::create_link(LinkType::SolarmanV5);
    
    // Test that LinkFsm implements ILink contract
    // This is a basic smoke test to ensure the interface is working
    
    // Test initial state
    EXPECT_EQ(link->get_current_state(), LinkState::Disconnected);
    
    // Test state transitions
    link->handle_event(LinkEvent::Connect);
    EXPECT_EQ(link->get_current_state(), LinkState::Connecting);
    
    link->handle_event(LinkEvent::ConnectionSuccess);
    EXPECT_EQ(link->get_current_state(), LinkState::Connected);
    
    link->handle_event(LinkEvent::Disconnect);
    EXPECT_EQ(link->get_current_state(), LinkState::Disconnected);
}