#pragma once

#include <cstddef>
#include <cstdint>

// Solarman V5 framing taken from the production 1.7.5 firmware:
// firmware/src/transport/SolarmanV5Transport.cpp,
// firmware/src/transport/SolarmanFrameChecks.h and
// firmware/test/host/test_solarman_frames.cpp (tag v1.7.5-firmware).
namespace deye::v5 {

inline constexpr uint8_t kFrameStart = 0xA5;
inline constexpr uint8_t kFrameEnd = 0x15;
inline constexpr uint16_t kCtrlRequest = 0x4510;   // wire: 0x10 0x45
inline constexpr uint16_t kCtrlResponse = 0x1510;  // wire: 0x10 0x15
inline constexpr size_t kHeaderBytes = 10;         // len(2) + ctrl(2) + seq(2) + sn(4)
inline constexpr size_t kRequestServiceBytes = 15; // type(1) + sensor(2) + time(12)
inline constexpr size_t kResponseServiceBytes = 14;// type(1) + sensor(1) + time(12)
inline constexpr size_t kMaxModbusBytes = 200;
inline constexpr size_t kMinModbusResponseBytes = 5;

enum class ParseStatus : uint8_t {
    kOk,
    kShortReply,
    kInvalidFrame,
    kChecksumMismatch,
    kLengthMismatch,
    kStaleSequence,
    kWrongSerial,
    kModbusCrcMismatch,
    kBufferTooSmall,
};

uint16_t modbus_crc16(const uint8_t* data, size_t len);

// Modbus FC03 read-holding-registers request, 8 bytes, little-endian CRC.
size_t build_modbus_read_request(uint8_t slave_id, uint16_t start_addr,
                                 uint16_t count, uint8_t* out, size_t capacity);

// FC03 / 0x83 exception response validation, as in SolarmanFrameChecks.h.
bool valid_modbus_read_response(const uint8_t* frame, size_t len,
                                uint8_t slave_id, size_t max_byte_count);

// V5 checksum: low 8 bits of the sum of bytes [1 .. len-1] (excluding 0xA5
// start, checksum byte itself and 0x15 end).
uint8_t checksum(const uint8_t* data, size_t len);

// LSW5 5406 may report payload length +/-1 from the actual length.
bool v5_payload_length_matches(uint16_t declared_length, size_t actual_length);

// header = bytes [1..10]; rest = bytes [11..]; rest has payload_length bytes
// followed by checksum and 0x15.
bool valid_v5_trailer(const uint8_t header[kHeaderBytes], const uint8_t* rest,
                      size_t payload_length);

// Build a Solarman V5 request wrapping a raw Modbus RTU request.
// Returns total frame length, or 0 on invalid input / insufficient capacity.
size_t build_request(uint16_t seq, uint32_t logger_sn,
                     const uint8_t* modbus, size_t modbus_len,
                     uint8_t* out, size_t capacity);

// Build a Solarman V5 response wrapping a raw Modbus RTU response (for tests
// and the LSW5 simulator). Uses the 14-byte response service block.
size_t build_response(uint16_t seq, uint32_t logger_sn,
                      const uint8_t* modbus, size_t modbus_len,
                      uint8_t* out, size_t capacity);

// Validate a V5 response and extract the inner Modbus RTU response.
// logger_sn == 0 accepts any serial (SN learning); otherwise exact match required.
ParseStatus parse_response(const uint8_t* buf, size_t len,
                           uint8_t expected_seq_lo, uint32_t logger_sn,
                           uint8_t* modbus_out, size_t modbus_capacity,
                           size_t* modbus_len_out);

}  // namespace deye::v5
