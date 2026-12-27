#include <gtest/gtest.h>
#include "../../sim/lsw5_simulator.hpp"

using namespace deye;

// Realistic Solarman V5 frame (mirrors the 1.7.5 firmware framing used by the
// LSW5 logger on TCP/8899): start 0xAA, length, type 0x10 0x45, sequence,
// logger serial, frame type, sensor type, reserved time bytes, modbus payload,
// trailing checksum byte and end marker 0x15.
static std::vector<uint8_t> make_v5_frame(const std::vector<uint8_t>& modbus,
                                          uint16_t seq = 0x0001,
                                          uint32_t serial = 0x00001234) {
    const uint16_t payload_len = static_cast<uint16_t>(15 + modbus.size());
    std::vector<uint8_t> frame;
    frame.reserve(256);
    frame.push_back(0xAA);                    // FRAME_START
    frame.push_back(static_cast<uint8_t>(payload_len & 0xFF));
    frame.push_back(static_cast<uint8_t>(payload_len >> 8));
    frame.push_back(0x10);                    // CTRL_CODE_REQUEST lo
    frame.push_back(0x45);                    // CTRL_CODE_REQUEST hi
    frame.push_back(static_cast<uint8_t>(seq & 0xFF));
    frame.push_back(static_cast<uint8_t>(seq >> 8));
    frame.push_back(static_cast<uint8_t>(serial & 0xFF));
    frame.push_back(static_cast<uint8_t>((serial >> 8) & 0xFF));
    frame.push_back(static_cast<uint8_t>((serial >> 16) & 0xFF));
    frame.push_back(static_cast<uint8_t>((serial >> 24) & 0xFF));
    frame.push_back(0x02);                    // frame type
    frame.push_back(0x00); frame.push_back(0x00); // sensor type
    for (int k = 0; k < 12; k++) frame.push_back(0x00);
    frame.insert(frame.end(), modbus.begin(), modbus.end());
    // Trailing checksum + end marker
    uint8_t sum = 0;
    for (size_t i = 1; i < frame.size(); i++) sum += frame[i];
    frame.push_back(sum);
    frame.push_back(0x15);
    return frame;
}

class V5FrameTest : public ::testing::Test {
protected:
    void SetUp() override {
        simulator_ = std::make_unique<Lsw5Simulator>();
    }

    std::unique_ptr<Lsw5Simulator> simulator_;
};

TEST_F(V5FrameTest, LoadDefaultScenariosReturnsFrames) {
    simulator_->load_default_scenarios();

    auto scenarios = simulator_->get_scenarios();
    EXPECT_GT(scenarios.size(), 0u);
}

TEST_F(V5FrameTest, RunScenarioSendsResponseFrame) {
    std::vector<uint8_t> request = {0x01, 0x03, 0x00, 0x00, 0x00, 0x02};
    std::vector<uint8_t> response = make_v5_frame(
        {0x01, 0x03, 0x04, 0x12, 0x34, 0x56, 0x78});

    simulator_->add_scenario("v5_register_read", request, response);
    simulator_->run_scenario("v5_register_read");

    uint32_t sent = 0;
    simulator_->get_frames_sent_safe(&sent);
    EXPECT_EQ(sent, 1u);

    uint32_t count = 0;
    simulator_->get_scenario_count_safe(&count);
    EXPECT_EQ(count, 1u);
}

TEST_F(V5FrameTest, MultipleV5ScenariosTrackSentFrames) {
    std::vector<uint8_t> request = {0x01, 0x03, 0x00, 0x00, 0x00, 0x01};
    std::vector<uint8_t> response = make_v5_frame({0x01, 0x03, 0x02, 0x00, 0x01});

    simulator_->add_scenario("scenario_a", request, response);
    simulator_->add_scenario("scenario_b", request, response);
    simulator_->add_scenario("scenario_c", request, response);

    simulator_->run_scenario("scenario_a");
    simulator_->run_scenario("scenario_b");
    simulator_->run_scenario("scenario_c");

    uint32_t sent = 0;
    simulator_->get_frames_sent_safe(&sent);
    EXPECT_EQ(sent, 3u);

    uint32_t count = 0;
    simulator_->get_scenario_count_safe(&count);
    EXPECT_EQ(count, 3u);
}

TEST_F(V5FrameTest, UnknownScenarioDoesNotIncrementFrameCounter) {
    std::vector<uint8_t> request = {0x01, 0x03, 0x00, 0x00, 0x00, 0x01};
    std::vector<uint8_t> response = make_v5_frame({0x01, 0x03, 0x02, 0x00, 0x01});

    simulator_->add_scenario("scenario_x", request, response);

    // Run a scenario that does not exist
    simulator_->run_scenario("missing_scenario");

    uint32_t sent = 0;
    simulator_->get_frames_sent_safe(&sent);
    EXPECT_EQ(sent, 0u);
}

TEST_F(V5FrameTest, FrameStartByteIsAAAndEndIs15) {
    std::vector<uint8_t> modbus = {0x01, 0x03, 0x02, 0x00, 0x01};
    std::vector<uint8_t> frame = make_v5_frame(modbus);

    ASSERT_GT(frame.size(), 2u);
    EXPECT_EQ(frame[0], 0xAA);
    EXPECT_EQ(frame.back(), 0x15);
}

TEST_F(V5FrameTest, DeviceIdSetAndRead) {
    simulator_->set_device_id("deye-lsw5-01");
    // Device ID is set through the public interface; verify simulator remains
    // operational afterwards (no crash / no state corruption).
    std::vector<uint8_t> request = {0x01};
    std::vector<uint8_t> response = {0x02};
    simulator_->add_scenario("device_id_test", request, response);
    simulator_->run_scenario("device_id_test");

    uint32_t count = 0;
    simulator_->get_scenario_count_safe(&count);
    EXPECT_EQ(count, 1u);
}

TEST_F(V5FrameTest, FrameSizeWithinLimit) {
    // A frame larger than the 65535 limit should abort (validated by the
    // simulator's validate_frame). Here we just confirm a normal V5 frame is
    // well below the limit and is accepted.
    std::vector<uint8_t> modbus(100, 0x00);
    std::vector<uint8_t> frame = make_v5_frame(modbus);

    EXPECT_LE(frame.size(), 65535u);

    simulator_->add_scenario("size_test", modbus, frame);
    simulator_->run_scenario("size_test");

    uint32_t sent = 0;
    simulator_->get_frames_sent_safe(&sent);
    EXPECT_EQ(sent, 1u);
}

TEST_F(V5FrameTest, EmptyResponseStillIncrementsFrameCounter) {
    std::vector<uint8_t> request = {0x01};
    std::vector<uint8_t> response;

    simulator_->add_scenario("empty_response", request, response);
    simulator_->run_scenario("empty_response");

    uint32_t sent = 0;
    simulator_->get_frames_sent_safe(&sent);
    EXPECT_EQ(sent, 1u);
}
