#include "v5.hpp"

#include <cstring>

namespace deye::v5 {

namespace {

uint16_t read_u16_le(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

uint32_t read_u32_le(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

void append_u16_le(uint8_t* out, uint16_t value) {
    out[0] = static_cast<uint8_t>(value & 0xFF);
    out[1] = static_cast<uint8_t>(value >> 8);
}

void append_u32_le(uint8_t* out, uint32_t value) {
    out[0] = static_cast<uint8_t>(value & 0xFF);
    out[1] = static_cast<uint8_t>((value >> 8) & 0xFF);
    out[2] = static_cast<uint8_t>((value >> 16) & 0xFF);
    out[3] = static_cast<uint8_t>((value >> 24) & 0xFF);
}

size_t build_frame(uint16_t seq, uint32_t logger_sn, uint16_t ctrl,
                   size_t service_bytes, const uint8_t* modbus,
                   size_t modbus_len, uint8_t* out, size_t capacity) {
    if (!out || !modbus || modbus_len == 0 || modbus_len > kMaxModbusBytes) {
        return 0;
    }
    const size_t payload_len = service_bytes + modbus_len;
    if (payload_len > 0xFFFFu) {
        return 0;
    }
    const size_t total = 1 + kHeaderBytes + payload_len + 2;
    if (total > capacity) {
        return 0;
    }

    size_t i = 0;
    out[i++] = kFrameStart;
    append_u16_le(out + i, static_cast<uint16_t>(payload_len));
    i += 2;
    append_u16_le(out + i, ctrl);
    i += 2;
    append_u16_le(out + i, seq);
    i += 2;
    append_u32_le(out + i, logger_sn);
    i += 4;

    // Service block: request has 15 bytes (0x02 + sensor 2 + time 12),
    // response has 14 bytes (0x02 + 0x01 + time 12).
    out[i++] = 0x02;
    out[i++] = (service_bytes == kRequestServiceBytes) ? 0x00 : 0x01;
    const size_t remaining_service = service_bytes - 2;
    std::memset(out + i, 0, remaining_service);
    i += remaining_service;

    std::memcpy(out + i, modbus, modbus_len);
    i += modbus_len;
    const uint8_t csum = checksum(out, i);
    out[i++] = csum;
    out[i++] = kFrameEnd;
    return i;
}

}  // namespace

uint16_t modbus_crc16(const uint8_t* data, size_t len) {
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (uint8_t bit = 0; bit < 8; ++bit) {
            crc = (crc & 1) ? static_cast<uint16_t>((crc >> 1) ^ 0xA001)
                            : static_cast<uint16_t>(crc >> 1);
        }
    }
    return crc;
}

size_t build_modbus_read_request(uint8_t slave_id, uint16_t start_addr,
                                 uint16_t count, uint8_t* out, size_t capacity) {
    if (!out || capacity < 8 || count == 0 || count > 125) {
        return 0;
    }
    out[0] = slave_id;
    out[1] = 0x03;
    out[2] = static_cast<uint8_t>(start_addr >> 8);
    out[3] = static_cast<uint8_t>(start_addr & 0xFF);
    out[4] = static_cast<uint8_t>(count >> 8);
    out[5] = static_cast<uint8_t>(count & 0xFF);
    const uint16_t crc = modbus_crc16(out, 6);
    append_u16_le(out + 6, crc);
    return 8;
}

bool valid_modbus_read_response(const uint8_t* frame, size_t len,
                                uint8_t slave_id, size_t max_byte_count) {
    if (!frame || len < kMinModbusResponseBytes || frame[0] != slave_id) {
        return false;
    }
    size_t expected_len = 0;
    if (frame[1] == 0x03) {
        const uint8_t byte_count = frame[2];
        if (byte_count == 0 || (byte_count & 1) || byte_count > max_byte_count) {
            return false;
        }
        expected_len = 3u + byte_count + 2u;
    } else if (frame[1] == 0x83) {
        expected_len = 5;
    } else {
        return false;
    }
    if (len != expected_len) {
        return false;
    }
    return modbus_crc16(frame, len - 2) == read_u16_le(frame + len - 2);
}

uint8_t checksum(const uint8_t* data, size_t len) {
    // 1.7.5: sum of bytes [1 .. checksum_index-1], i.e. excludes start (0xA5)
    // and excludes checksum+end. Caller passes frame pointer and the number of
    // bytes before checksum (so data[0]=0xA5 start, data[1..len-1] are summed).
    uint8_t sum = 0;
    for (size_t i = 1; i < len; ++i) {
        sum = static_cast<uint8_t>(sum + data[i]);
    }
    return sum;
}

bool v5_payload_length_matches(uint16_t declared_length, size_t actual_length) {
    if (actual_length < 14) {
        return false;
    }
    const size_t declared = declared_length;
    return actual_length == declared || actual_length + 1 == declared ||
           actual_length == declared + 1;
}

bool valid_v5_trailer(const uint8_t header[kHeaderBytes], const uint8_t* rest,
                      size_t payload_length) {
    if (!header || !rest || payload_length < 14) {
        return false;
    }
    uint8_t sum = 0;
    for (size_t i = 0; i < kHeaderBytes; ++i) {
        sum = static_cast<uint8_t>(sum + header[i]);
    }
    for (size_t i = 0; i < payload_length; ++i) {
        sum = static_cast<uint8_t>(sum + rest[i]);
    }
    return sum == rest[payload_length] && rest[payload_length + 1] == kFrameEnd;
}

size_t build_request(uint16_t seq, uint32_t logger_sn,
                     const uint8_t* modbus, size_t modbus_len,
                     uint8_t* out, size_t capacity) {
    return build_frame(seq, logger_sn, kCtrlRequest, kRequestServiceBytes,
                       modbus, modbus_len, out, capacity);
}

size_t build_response(uint16_t seq, uint32_t logger_sn,
                      const uint8_t* modbus, size_t modbus_len,
                      uint8_t* out, size_t capacity) {
    return build_frame(seq, logger_sn, kCtrlResponse, kResponseServiceBytes,
                       modbus, modbus_len, out, capacity);
}

ParseStatus parse_response(const uint8_t* buf, size_t len,
                           uint8_t expected_seq_lo, uint32_t logger_sn,
                           uint8_t* modbus_out, size_t modbus_capacity,
                           size_t* modbus_len_out) {
    const size_t min_frame = 1 + kHeaderBytes + kResponseServiceBytes + 2;
    if (!buf || len < min_frame) {
        return ParseStatus::kShortReply;
    }
    if (buf[0] != kFrameStart || buf[len - 1] != kFrameEnd) {
        return ParseStatus::kInvalidFrame;
    }

    const uint8_t* header = buf + 1;
    const uint16_t declared_length = read_u16_le(header);
    const uint16_t ctrl = read_u16_le(header + 2);
    if (ctrl != kCtrlResponse) {
        return ParseStatus::kInvalidFrame;
    }
    if ((header[4] & 0xFF) != expected_seq_lo) {
        return ParseStatus::kStaleSequence;
    }
    const uint32_t sn = read_u32_le(header + 6);
    if (logger_sn != 0 && sn != logger_sn) {
        return ParseStatus::kWrongSerial;
    }

    const uint8_t* rest = buf + 1 + kHeaderBytes;
    const size_t max_payload = len - (1 + kHeaderBytes) - 2;
    bool trailer_ok = false;
    size_t payload_length = 0;
    for (int delta = -1; delta <= 1; ++delta) {
        const int candidate = static_cast<int>(declared_length) + delta;
        if (candidate < static_cast<int>(kResponseServiceBytes) ||
            static_cast<size_t>(candidate) > max_payload) {
            continue;
        }
        if (v5_payload_length_matches(declared_length,
                                      static_cast<size_t>(candidate)) &&
            valid_v5_trailer(header, rest, static_cast<size_t>(candidate))) {
            payload_length = static_cast<size_t>(candidate);
            trailer_ok = true;
            break;
        }
    }
    if (!trailer_ok) {
        return ParseStatus::kChecksumMismatch;
    }

    const size_t modbus_len = payload_length - kResponseServiceBytes;
    if (modbus_len < kMinModbusResponseBytes || modbus_len > kMaxModbusBytes) {
        return ParseStatus::kLengthMismatch;
    }
    const uint8_t* modbus = rest + kResponseServiceBytes;
    if (modbus_crc16(modbus, modbus_len - 2) != read_u16_le(modbus + modbus_len - 2)) {
        return ParseStatus::kModbusCrcMismatch;
    }
    if (modbus_len > modbus_capacity) {
        return ParseStatus::kBufferTooSmall;
    }
    if (modbus_out) {
        std::memcpy(modbus_out, modbus, modbus_len);
    }
    if (modbus_len_out) {
        *modbus_len_out = modbus_len;
    }
    return ParseStatus::kOk;
}

}  // namespace deye::v5
