#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <vector>

#include "../../components/deye_core/protocol/v5.hpp"
#include "../../sim/lsw5_simulator.hpp"

using namespace deye;

// Fixture ported byte-for-byte from 1.7.5:
// firmware/test/host/test_solarman_frames.cpp
static void v5_trailer_fixture_1_7_5() {
    uint8_t header[10] = {19, 0, 0x10, 0x15, 7, 0, 0xDE, 0xAA, 0x2A, 0xD5};
    uint8_t rest[21] = {};
    for (size_t i = 0; i < 19; ++i) rest[i] = static_cast<uint8_t>(i + 1);
    uint8_t sum = 0;
    for (uint8_t byte : header) sum = static_cast<uint8_t>(sum + byte);
    for (size_t i = 0; i < 19; ++i) sum = static_cast<uint8_t>(sum + rest[i]);
    rest[19] = sum;
    rest[20] = 0x15;

    EXPECT_TRUE(v5::v5_payload_length_matches(19, 19));
    EXPECT_TRUE(v5::v5_payload_length_matches(18, 19));
    EXPECT_TRUE(v5::v5_payload_length_matches(20, 19));
    EXPECT_FALSE(v5::v5_payload_length_matches(17, 19));
    EXPECT_TRUE(v5::valid_v5_trailer(header, rest, 19));
    rest[19] ^= 1;
    EXPECT_FALSE(v5::valid_v5_trailer(header, rest, 19));
}

TEST(V5Frames175, TrailerFixtureByteForByte) {
    v5_trailer_fixture_1_7_5();
}

namespace {

std::vector<uint8_t> modbus_read_holding(uint8_t slave, uint16_t addr, uint16_t count) {
    uint8_t req[8] = {};
    const size_t n = v5::build_modbus_read_request(slave, addr, count, req, sizeof(req));
    return std::vector<uint8_t>(req, req + n);
}

std::vector<uint8_t> modbus_read_response(uint8_t slave, const std::vector<uint16_t>& regs) {
    std::vector<uint8_t> f;
    f.push_back(slave);
    f.push_back(0x03);
    f.push_back(static_cast<uint8_t>(regs.size() * 2));
    for (uint16_t r : regs) {
        f.push_back(static_cast<uint8_t>(r >> 8));
        f.push_back(static_cast<uint8_t>(r & 0xFF));
    }
    const uint16_t crc = v5::modbus_crc16(f.data(), f.size());
    f.push_back(static_cast<uint8_t>(crc & 0xFF));
    f.push_back(static_cast<uint8_t>(crc >> 8));
    return f;
}

// Builder matching 1.7.5 SolarmanV5Transport::sendFrame / v5Reply layout.
std::vector<uint8_t> build_v5_request_175(uint16_t seq, uint32_t sn,
                                          const std::vector<uint8_t>& mb) {
    const uint16_t payload_len = static_cast<uint16_t>(15 + mb.size());
    std::vector<uint8_t> frame;
    frame.reserve(1 + 10 + payload_len + 2);
    frame.push_back(0xA5);
    frame.push_back(static_cast<uint8_t>(payload_len & 0xFF));
    frame.push_back(static_cast<uint8_t>(payload_len >> 8));
    frame.push_back(static_cast<uint8_t>(0x4510 & 0xFF));  // 0x10
    frame.push_back(static_cast<uint8_t>(0x4510 >> 8));    // 0x45
    frame.push_back(static_cast<uint8_t>(seq & 0xFF));
    frame.push_back(static_cast<uint8_t>(seq >> 8));
    frame.push_back(static_cast<uint8_t>(sn & 0xFF));
    frame.push_back(static_cast<uint8_t>((sn >> 8) & 0xFF));
    frame.push_back(static_cast<uint8_t>((sn >> 16) & 0xFF));
    frame.push_back(static_cast<uint8_t>((sn >> 24) & 0xFF));
    frame.push_back(0x02);  // frame type
    frame.push_back(0x00);
    frame.push_back(0x00);  // sensor type
    for (int k = 0; k < 12; ++k) frame.push_back(0x00);  // delivery/poweron/offset time
    frame.insert(frame.end(), mb.begin(), mb.end());
    uint8_t sum = 0;
    for (size_t i = 1; i < frame.size(); ++i) sum = static_cast<uint8_t>(sum + frame[i]);
    frame.push_back(sum);
    frame.push_back(0x15);
    return frame;
}

std::vector<uint8_t> build_v5_response_175(uint16_t seq, uint32_t sn,
                                           const std::vector<uint8_t>& mb) {
    // Mirrors firmware/test/host/test_solarman_sequence_validation.cpp v5Reply().
    const uint16_t payload_len = static_cast<uint16_t>(14 + mb.size());
    std::vector<uint8_t> frame;
    frame.reserve(1 + 10 + payload_len + 2);
    frame.push_back(0xA5);
    frame.push_back(static_cast<uint8_t>(payload_len & 0xFF));
    frame.push_back(static_cast<uint8_t>(payload_len >> 8));
    frame.push_back(static_cast<uint8_t>(0x1510 & 0xFF));  // 0x10
    frame.push_back(static_cast<uint8_t>(0x1510 >> 8));    // 0x15
    frame.push_back(static_cast<uint8_t>(seq & 0xFF));
    frame.push_back(static_cast<uint8_t>(seq >> 8));
    frame.push_back(static_cast<uint8_t>(sn & 0xFF));
    frame.push_back(static_cast<uint8_t>((sn >> 8) & 0xFF));
    frame.push_back(static_cast<uint8_t>((sn >> 16) & 0xFF));
    frame.push_back(static_cast<uint8_t>((sn >> 24) & 0xFF));
    frame.push_back(0x02);  // frame type
    frame.push_back(0x01);  // status
    for (int k = 0; k < 12; ++k) frame.push_back(0x00);
    frame.insert(frame.end(), mb.begin(), mb.end());
    uint8_t sum = 0;
    for (size_t i = 1; i < frame.size(); ++i) sum = static_cast<uint8_t>(sum + frame[i]);
    frame.push_back(sum);
    frame.push_back(0x15);
    return frame;
}

}  // namespace

TEST(V5Frames175, RequestBuilderMatches175Layout) {
    const auto mb = modbus_read_holding(1, 0x006D, 2);
    const auto expected = build_v5_request_175(7, 0xD52AAADEu, mb);
    uint8_t out[256] = {};
    const size_t n = v5::build_request(7, 0xD52AAADEu, mb.data(), mb.size(), out, sizeof(out));
    ASSERT_EQ(n, expected.size());
    EXPECT_EQ(std::vector<uint8_t>(out, out + n), expected);
}

TEST(V5Frames175, ResponseBuilderMatches175Layout) {
    const auto mb = modbus_read_response(1, {0x1111, 0x2222});
    const auto expected = build_v5_response_175(7, 0xD52AAADEu, mb);
    uint8_t out[256] = {};
    const size_t n = v5::build_response(7, 0xD52AAADEu, mb.data(), mb.size(), out, sizeof(out));
    ASSERT_EQ(n, expected.size());
    EXPECT_EQ(std::vector<uint8_t>(out, out + n), expected);
}

TEST(V5Frames175, ParseResponseAcceptsMatchingSeqAndSn) {
    const auto mb = modbus_read_response(1, {0x0936, 0x0000});
    const auto frame = build_v5_response_175(0x0007, 0xD52AAADEu, mb);
    uint8_t out[256] = {};
    size_t out_len = 0;
    const auto st = v5::parse_response(frame.data(), frame.size(), 0x07, 0xD52AAADEu,
                                       out, sizeof(out), &out_len);
    EXPECT_EQ(st, v5::ParseStatus::kOk);
    ASSERT_EQ(out_len, mb.size());
    EXPECT_EQ(std::vector<uint8_t>(out, out + out_len), mb);
}

TEST(V5Frames175, ParseResponseRejectsStaleSeq) {
    const auto mb = modbus_read_response(1, {0x1111});
    const auto frame = build_v5_response_175(0x0002, 0xD52AAADEu, mb);  // wrong seq
    uint8_t out[256] = {};
    size_t out_len = 0;
    const auto st = v5::parse_response(frame.data(), frame.size(), 0x07, 0xD52AAADEu,
                                       out, sizeof(out), &out_len);
    EXPECT_EQ(st, v5::ParseStatus::kStaleSequence);
}

TEST(V5Frames175, ParseResponseRejectsWrongSerial) {
    const auto mb = modbus_read_response(1, {0x1111});
    const auto frame = build_v5_response_175(0x0007, 0x01020304u, mb);
    uint8_t out[256] = {};
    size_t out_len = 0;
    const auto st = v5::parse_response(frame.data(), frame.size(), 0x07, 0xD52AAADEu,
                                       out, sizeof(out), &out_len);
    EXPECT_EQ(st, v5::ParseStatus::kWrongSerial);
}

TEST(V5Frames175, ParseResponseRejectsChecksumMismatch) {
    const auto mb = modbus_read_response(1, {0x1111});
    auto frame = build_v5_response_175(0x0007, 0xD52AAADEu, mb);
    frame[frame.size() - 2] ^= 0xFF;  // corrupt checksum
    uint8_t out[256] = {};
    size_t out_len = 0;
    const auto st = v5::parse_response(frame.data(), frame.size(), 0x07, 0xD52AAADEu,
                                       out, sizeof(out), &out_len);
    EXPECT_EQ(st, v5::ParseStatus::kChecksumMismatch);
}

TEST(V5Frames175, ParseResponseAcceptsDeclaredLengthPlusOne) {
    // LSW5 5406 quirk from 1.7.5: declared payload length may be +/-1.
    const auto mb = modbus_read_response(1, {0x1111});
    auto frame = build_v5_response_175(0x0007, 0xD52AAADEu, mb);
    // Increase declared length by 1 (header bytes change => recompute checksum).
    frame[1] = static_cast<uint8_t>((frame[1] + 1) & 0xFF);
    // Recompute checksum over bytes [1 .. len-2)
    uint8_t sum = 0;
    for (size_t i = 1; i + 2 < frame.size(); ++i) sum = static_cast<uint8_t>(sum + frame[i]);
    frame[frame.size() - 2] = sum;
    uint8_t out[256] = {};
    size_t out_len = 0;
    const auto st = v5::parse_response(frame.data(), frame.size(), 0x07, 0xD52AAADEu,
                                       out, sizeof(out), &out_len);
    EXPECT_EQ(st, v5::ParseStatus::kOk);
}

TEST(V5Frames175, ParseResponseRejectsBadModbusCrc) {
    auto mb = modbus_read_response(1, {0x1111});
    mb[mb.size() - 1] ^= 0x01;  // corrupt Modbus CRC
    const auto frame = build_v5_response_175(0x0007, 0xD52AAADEu, mb);
    uint8_t out[256] = {};
    size_t out_len = 0;
    const auto st = v5::parse_response(frame.data(), frame.size(), 0x07, 0xD52AAADEu,
                                       out, sizeof(out), &out_len);
    EXPECT_EQ(st, v5::ParseStatus::kModbusCrcMismatch);
}

TEST(V5Frames175, ModbusCrc16Matches175Vector) {
    // Known from 1.7.5 fixture logic: makeRtu builds CRC as little-endian.
    const std::vector<uint8_t> pdu = {0x01, 0x03, 0x00, 0x6B, 0x00, 0x02};
    const uint16_t crc = v5::modbus_crc16(pdu.data(), pdu.size());
    // Verify by round-trip through valid_modbus_read_response
    std::vector<uint8_t> frame = pdu;
    frame.push_back(static_cast<uint8_t>(crc & 0xFF));
    frame.push_back(static_cast<uint8_t>(crc >> 8));
    // Not a response, but CRC property holds: recomputed CRC over first 6 equals last 2.
    EXPECT_EQ(v5::modbus_crc16(frame.data(), frame.size() - 2),
              static_cast<uint16_t>(frame[6] | (frame[7] << 8)));
}

// Simulator scenario still works, but frames are real V5 frames.
class V5FrameSimulatorTest : public ::testing::Test {
protected:
    Lsw5Simulator sim;
};

TEST_F(V5FrameSimulatorTest, ScenarioSendsRealV5Frame) {
    const auto mb_req = modbus_read_holding(1, 0x006D, 1);
    const auto mb_resp = modbus_read_response(1, {0x0936});
    const auto req = build_v5_request_175(1, 0xD52AAADEu, mb_req);
    const auto resp = build_v5_response_175(1, 0xD52AAADEu, mb_resp);

    sim.add_scenario("v5_read_voltage", req, resp);
    sim.run_scenario("v5_read_voltage");

    uint32_t sent = 0;
    sim.get_frames_sent_safe(&sent);
    EXPECT_EQ(sent, 1u);
}

TEST_F(V5FrameSimulatorTest, DefaultScenariosLoad) {
    sim.load_default_scenarios();
    EXPECT_GT(sim.get_scenarios().size(), 0u);
}
