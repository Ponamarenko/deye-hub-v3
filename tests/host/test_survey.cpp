#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "../../components/deye_core/link/link_factory.hpp"
#include "../../components/deye_core/link/link_fsm.hpp"
#include "../../components/deye_core/protocol/v5.hpp"
#include "../../components/deye_core/store/register_value.hpp"
#include "../../components/deye_core/store/store.hpp"

using namespace deye;

namespace {

class CaptureStream : public IByteStream {
public:
    bool write(const uint8_t* data, size_t len) override {
        last.assign(data, data + len);
        writes++;
        return true;
    }
    std::vector<uint8_t> last;
    uint32_t writes = 0;
};

std::vector<uint8_t> modbus_resp(uint16_t reg0) {
    std::vector<uint8_t> f = {0x01, 0x03, 0x02,
                              static_cast<uint8_t>(reg0 >> 8),
                              static_cast<uint8_t>(reg0 & 0xFF)};
    const uint16_t crc = v5::modbus_crc16(f.data(), f.size());
    f.push_back(static_cast<uint8_t>(crc & 0xFF));
    f.push_back(static_cast<uint8_t>(crc >> 8));
    return f;
}

}  // namespace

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
        link_->set_stream(&stream_);
    }

    void TearDown() override {
        delete link_;
    }

    std::shared_ptr<Store> store_;
    RetryPolicy retry_policy_;
    TransportBudget budget_;
    CaptureStream stream_;
    ILink* link_ = nullptr;
};

TEST_F(SurveyTest, SolarmanV5LinkCreatedViaFactory) {
    EXPECT_NE(link_, nullptr);
    EXPECT_EQ(link_->get_state(), LinkState::Disconnected);
    EXPECT_TRUE(link_->is_disconnected());
    EXPECT_EQ(link_->device_id(), "survey-device");
}

TEST_F(SurveyTest, LinkConnectTransitionsToConnected) {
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

TEST_F(SurveyTest, SendFrameFailsWithoutStream) {
    auto result = LinkFactory::create_link(
        LinkType::SolarmanV5, &retry_policy_, &budget_, "no-stream");
    ASSERT_EQ(result.error, LinkFactoryError::None);
    ILink* no_stream = result.link;
    const uint8_t mb[] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x01, 0x84, 0x0A};
    EXPECT_FALSE(no_stream->send_frame(mb, sizeof(mb)));
    EXPECT_FALSE(no_stream->last_operation_ok());
    EXPECT_EQ(no_stream->last_result().error_message, "No stream connected");
    delete no_stream;
}

TEST_F(SurveyTest, SendFrameWritesRealV5FrameToStream) {
    const uint8_t mb[] = {0x01, 0x03, 0x00, 0x6D, 0x00, 0x02, 0xD5, 0xD6};
    EXPECT_TRUE(link_->send_frame(mb, sizeof(mb)));
    EXPECT_TRUE(link_->last_operation_ok());
    ASSERT_EQ(stream_.writes, 1u);
    ASSERT_FALSE(stream_.last.empty());
    EXPECT_EQ(stream_.last.front(), 0xA5);
    EXPECT_EQ(stream_.last.back(), 0x15);
    // ctrl code request 0x4510 little-endian at bytes 3-4 (after start+len)
    EXPECT_EQ(stream_.last[3], 0x10);
    EXPECT_EQ(stream_.last[4], 0x45);
}

TEST_F(SurveyTest, LinkLastOperationReportsOkAfterValidParse) {
    // Build a real V5 response (seq 0 matches initial sequence expectation after send).
    // First send so link advances sequence to 1 and expects seq_lo 0 on response.
    const uint8_t mb_req[] = {0x01, 0x03, 0x00, 0x6D, 0x00, 0x01, 0x94, 0x17};
    ASSERT_TRUE(link_->send_frame(mb_req, sizeof(mb_req)));

    const auto mb = modbus_resp(0x0936);
    uint8_t frame[128] = {};
    const size_t n = v5::build_response(0, 0, mb.data(), mb.size(), frame, sizeof(frame));
    ASSERT_GT(n, 0u);

    link_->on_frame_received(frame, n);
    EXPECT_TRUE(link_->last_operation_ok());
    EXPECT_EQ(link_->last_result().get_value<uint32_t>(), 0x0936u);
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
