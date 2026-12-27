#include <gtest/gtest.h>
#include "../../components/deye_core/link/link_factory.hpp"
#include "../../components/deye_core/link/link_fsm.hpp"

using namespace deye;

class LinkFactoryTest : public ::testing::Test {
protected:
    void SetUp() override {
        retry_policy = new RetryPolicy();
        budget = new TransportBudget();
    }

    void TearDown() override {
        delete budget;
        delete retry_policy;
    }

    RetryPolicy* retry_policy;
    TransportBudget* budget;
};

TEST_F(LinkFactoryTest, CreateSolarmanV5Link) {
    LinkCreationResult result = LinkFactory::create_link(
        LinkType::SolarmanV5, retry_policy, budget, "test-device");

    ASSERT_EQ(result.error, LinkFactoryError::None);
    ASSERT_NE(result.link, nullptr);
    EXPECT_EQ(result.link->get_state(), LinkState::Disconnected);
    EXPECT_TRUE(result.link->is_disconnected());

    delete result.link;
}

TEST_F(LinkFactoryTest, CreateSolarmanV5LinkByName) {
    LinkCreationResult result = LinkFactory::create_link(
        "solarman_v5", retry_policy, budget, "test-device");

    ASSERT_EQ(result.error, LinkFactoryError::None);
    ASSERT_NE(result.link, nullptr);
    EXPECT_EQ(result.link->get_state(), LinkState::Disconnected);

    delete result.link;
}

TEST_F(LinkFactoryTest, CreateReservedLinksReturnError) {
    LinkCreationResult result1 = LinkFactory::create_link(
        LinkType::ModbusRTU, retry_policy, budget, "test-device");
    EXPECT_EQ(result1.error, LinkFactoryError::NotImplemented);
    EXPECT_EQ(result1.link, nullptr);

    LinkCreationResult result2 = LinkFactory::create_link(
        LinkType::BleWible, retry_policy, budget, "test-device");
    EXPECT_EQ(result2.error, LinkFactoryError::NotImplemented);
    EXPECT_EQ(result2.link, nullptr);
}

TEST_F(LinkFactoryTest, CreateReservedLinksByNameReturnError) {
    LinkCreationResult result1 = LinkFactory::create_link(
        "modbus_rtu", retry_policy, budget, "test-device");
    EXPECT_EQ(result1.error, LinkFactoryError::NotImplemented);
    EXPECT_EQ(result1.link, nullptr);

    LinkCreationResult result2 = LinkFactory::create_link(
        "ble_wible", retry_policy, budget, "test-device");
    EXPECT_EQ(result2.error, LinkFactoryError::NotImplemented);
    EXPECT_EQ(result2.link, nullptr);
}

TEST_F(LinkFactoryTest, InvalidLinkTypeReturnsError) {
    LinkCreationResult result = LinkFactory::create_link(
        "invalid_type", retry_policy, budget, "test-device");
    EXPECT_EQ(result.error, LinkFactoryError::InvalidType);
    EXPECT_EQ(result.link, nullptr);
}

TEST_F(LinkFactoryTest, GetAvailableLinkTypes) {
    auto types = LinkFactory::get_available_link_types();

    EXPECT_EQ(types.size(), 3);
    bool found_solarman = false;
    bool found_modbus = false;
    bool found_ble = false;
    for (const auto& type : types) {
        if (type.find("solarman_v5") != std::string::npos) found_solarman = true;
        if (type.find("modbus_rtu") != std::string::npos) found_modbus = true;
        if (type.find("ble_wible") != std::string::npos) found_ble = true;
    }
    EXPECT_TRUE(found_solarman);
    EXPECT_TRUE(found_modbus);
    EXPECT_TRUE(found_ble);
}

TEST_F(LinkFactoryTest, GetLinkTypeDescriptions) {
    EXPECT_EQ(LinkFactory::get_link_type_description(LinkType::SolarmanV5),
        "Solarman V5 protocol link for Deye Hub communication");
    EXPECT_EQ(LinkFactory::get_link_type_description(LinkType::ModbusRTU),
        "Modbus RTU protocol link (NotImplemented)");
    EXPECT_EQ(LinkFactory::get_link_type_description(LinkType::BleWible),
        "WiBLE BLE link (NotImplemented)");
}

TEST_F(LinkFactoryTest, IsLinkTypeImplemented) {
    EXPECT_TRUE(LinkFactory::is_link_type_implemented(LinkType::SolarmanV5));
    EXPECT_FALSE(LinkFactory::is_link_type_implemented(LinkType::ModbusRTU));
    EXPECT_FALSE(LinkFactory::is_link_type_implemented(LinkType::BleWible));
}

// Contract test for ILink interface compliance on SolarmanV5Link
TEST_F(LinkFactoryTest, ILinkContractOnSolarmanV5Link) {
    LinkCreationResult result = LinkFactory::create_link(
        LinkType::SolarmanV5, retry_policy, budget, "test-device");

    ASSERT_EQ(result.error, LinkFactoryError::None);
    ASSERT_NE(result.link, nullptr);

    ILink* link = result.link;

    // Test initial state
    EXPECT_EQ(link->get_state(), LinkState::Disconnected);
    EXPECT_TRUE(link->is_disconnected());
    EXPECT_FALSE(link->is_connected());
    EXPECT_FALSE(link->is_connecting());
    EXPECT_FALSE(link->is_error());

    // Test state transitions via connect/disconnect
    link->connect();
    EXPECT_TRUE(link->is_connecting());

    link->disconnect();
    EXPECT_TRUE(link->is_disconnected());

    // Test device_id
    EXPECT_EQ(link->device_id(), "test-device");

    // Test can_send with budget
    EXPECT_TRUE(link->can_send(10));

    // Test tick (no-op for now, but should not crash)
    link->tick(1000);

    // Test on_frame_received with invalid frame
    link->on_frame_received(nullptr, 0);
    EXPECT_FALSE(link->last_operation_ok());

    delete link;
}
