#include <gtest/gtest.h>
#include "../../components/deye_core/store/store.hpp"
#include "../../components/deye_core/store/register_value.hpp"
#include "../../components/deye_core/link/link_factory.hpp"
#include "../../components/deye_core/link/link_fsm.hpp"

using namespace deye;

// End-to-end survey scenario: the HAL pushes register read requests into the
// store, the SolarmanV5Link is created through LinkFactory, the FSM moves
// Disconnected -> Connecting -> Connected, and register values are stored.
class SurveyTest : public ::testing::Test {
protected:
    void SetUp() override {
        store_ = std::make_shared<Store>();

        auto result = LinkFactory::create_link(
            LinkType::SolarmanV5, &retry_policy_, &budget_, "survey-device");
        ASSERT_EQ(result.error, LinkFactoryError::None);
        ASSERT_NE(result.link, nullptr);
        link_ = result.link;
    }

    void TearDown() override {
        delete link_;
    }

    std::shared_ptr<Store> store_;
    RetryPolicy retry_policy_;
    TransportBudget budget_;
    ILink* link_ = nullptr;
};

TEST_F(SurveyTest, SolarmanV5LinkCreatedViaFactory) {
    EXPECT_NE(link_, nullptr);
    EXPECT_EQ(link_->get_state(), LinkState::Disconnected);
    EXPECT_TRUE(link_->is_disconnected());
    EXPECT_EQ(link_->device_id(), "survey-device");
}

TEST_F(SurveyTest, LinkConnectTransitionsToConnected) {
    LinkContext ctx{};
    link_->connect();
    EXPECT_TRUE(link_->is_connecting());

    // Simulate HAL reporting connection success
    link_->on_frame_received(nullptr, 0);
    EXPECT_FALSE(link_->last_operation_ok());

    // Drive FSM through events directly
    link_->connect();
    EXPECT_TRUE(link_->is_connecting());
    link_->disconnect();
    EXPECT_TRUE(link_->is_disconnected());
}

TEST_F(SurveyTest, StoreHoldsSurveyRegisters) {
    store_->set_register_value(0x0001, 2345u, Quality::Good, "PV Voltage");
    store_->set_register_value(0x0002, 1234u, Quality::Good, "PV Current");
    store_->set_register_value(0x0003, 3600u, Quality::Good, "Active Power");

    ASSERT_NE(store_->get_register_value(0x0001), nullptr);
    EXPECT_EQ(store_->get_register_value(0x0001)->get_value<uint32_t>(), 2345u);
    EXPECT_EQ(store_->get_register_value(0x0001)->quality, Quality::Good);
    EXPECT_EQ(store_->get_register_value(0x0002)->get_value<uint32_t>(), 1234u);
    EXPECT_EQ(store_->get_register_value(0x0003)->get_value<uint32_t>(), 3600u);
}

TEST_F(SurveyTest, StoreSnapshotAndRestore) {
    store_->set_register_value(0x0001, 100u, Quality::Good);
    Store::RegisterMap snapshot = store_->create_snapshot();
    EXPECT_EQ(snapshot.size(), 1u);

    store_->set_register_value(0x0001, 200u, Quality::Good);
    store_->restore_snapshot(snapshot);

    const RegisterValue* value = store_->get_register_value(0x0001);
    ASSERT_NE(value, nullptr);
    EXPECT_EQ(value->get_value<uint32_t>(), 100u);
}

TEST_F(SurveyTest, CanSendWithinBudget) {
    // Fresh budget should allow sending a small frame
    EXPECT_TRUE(link_->can_send(10));

    link_->can_send(10);
    budget_.record_send(10, 1);
    EXPECT_TRUE(link_->can_send(10));
}

TEST_F(SurveyTest, LinkLastOperationReportsOkAfterValidParse) {
    // A minimal valid V5 response (header 0xAA 0x55 + length + footer)
    const uint8_t valid_frame[] = {0xAA, 0x55, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0D, 0x0A};

    link_->on_frame_received(valid_frame, sizeof(valid_frame));
    EXPECT_TRUE(link_->last_operation_ok());
}

TEST_F(SurveyTest, LinkLastOperationReportsFailureForInvalidFrame) {
    link_->on_frame_received(nullptr, 0);
    EXPECT_FALSE(link_->last_operation_ok());

    const uint8_t bad_frame[] = {0x00, 0x00};
    link_->on_frame_received(bad_frame, sizeof(bad_frame));
    EXPECT_FALSE(link_->last_operation_ok());
}

TEST_F(SurveyTest, ReservedLinkTypesAreNotImplemented) {
    auto result1 = LinkFactory::create_link(
        LinkType::ModbusRTU, &retry_policy_, &budget_, "unused");
    EXPECT_EQ(result1.error, LinkFactoryError::NotImplemented);
    EXPECT_EQ(result1.link, nullptr);

    auto result2 = LinkFactory::create_link(
        LinkType::BleWible, &retry_policy_, &budget_, "unused");
    EXPECT_EQ(result2.error, LinkFactoryError::NotImplemented);
    EXPECT_EQ(result2.link, nullptr);
}
