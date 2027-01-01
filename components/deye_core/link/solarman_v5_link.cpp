#include "solarman_v5_link.hpp"
#include "../protocol/v5.hpp"
#include <cstring>
#include <algorithm>

namespace deye {

SolarmanV5Link::SolarmanV5Link(RetryPolicy* retry_policy, TransportBudget* budget,
                               const std::string& device_id, uint32_t logger_sn)
    : fsm_(retry_policy)
    , retry_policy_(retry_policy)
    , budget_(budget)
    , device_id_(device_id)
    , logger_sn_(logger_sn) {
    last_result_.success = false;
    last_result_.quality = Quality::Bad;
}

LinkState SolarmanV5Link::get_state() const {
    return fsm_.get_current_state();
}

bool SolarmanV5Link::is_connected() const {
    return fsm_.is_connected();
}

bool SolarmanV5Link::is_connecting() const {
    return fsm_.is_connecting();
}

bool SolarmanV5Link::is_disconnected() const {
    return fsm_.is_disconnected();
}

bool SolarmanV5Link::is_error() const {
    return fsm_.is_error();
}

void SolarmanV5Link::connect() {
    LinkContext ctx{};
    ctx.last_activity_ms = 0;
    ctx.retry_count = 0;
    ctx.bytes_sent = 0;
    ctx.bytes_received = 0;
    fsm_.handle_event(LinkEvent::Connect, ctx);
}

void SolarmanV5Link::disconnect() {
    LinkContext ctx{};
    fsm_.handle_event(LinkEvent::Disconnect, ctx);
}

void SolarmanV5Link::tick(uint64_t now_ms) {
    // Drive the link FSM state machine (Cooldown -> Reconnect -> Connecting)
    fsm_.tick(now_ms);

    // Refresh transport budget (time-window based limits: per-minute, per-hour, per-day)
    if (budget_) {
        budget_->tick(now_ms);
    }
}

bool SolarmanV5Link::send_frame(const uint8_t* data, size_t len) {
    if (!stream_) {
        last_result_.success = false;
        last_result_.error_message = "No stream connected";
        last_result_.quality = Quality::Bad;
        return false;
    }
    if (!budget_ || !budget_->can_send(static_cast<uint32_t>(len))) {
        last_result_.success = false;
        last_result_.error_message = "Budget exceeded";
        last_result_.quality = Quality::Bad;
        return false;
    }

    std::vector<uint8_t> frame;
    if (!build_v5_request(data, len, frame)) {
        last_result_.success = false;
        last_result_.error_message = "Frame build failed";
        last_result_.quality = Quality::Bad;
        return false;
    }

    if (!stream_->write(frame.data(), frame.size())) {
        last_result_.success = false;
        last_result_.error_message = "Stream write failed";
        last_result_.quality = Quality::Bad;
        return false;
    }
    last_result_.success = true;
    last_result_.quality = Quality::Good;
    last_result_.execution_time_ms = 0;
    return true;
}

void SolarmanV5Link::on_frame_received(const uint8_t* data, size_t len) {
    RequestResult result;
    if (parse_v5_response(data, len, result)) {
        last_result_ = result;
    } else {
        last_result_.success = false;
        last_result_.error_message = "Parse failed";
        last_result_.quality = Quality::Bad;
    }
}

const RequestResult& SolarmanV5Link::last_result() const {
    return last_result_;
}

bool SolarmanV5Link::last_operation_ok() const {
    return last_result_.success;
}

bool SolarmanV5Link::can_send(uint32_t bytes) const {
    if (!budget_) {
        return false;
    }
    return budget_->can_send(bytes);
}

void SolarmanV5Link::set_stream(IByteStream* stream) {
    stream_ = stream;
}

const std::string& SolarmanV5Link::device_id() const {
    return device_id_;
}

bool SolarmanV5Link::build_v5_request(const uint8_t* data, size_t len,
                                       std::vector<uint8_t>& out) {
    // Real Solarman V5 (from 1.7.5): 0xA5 start, LE length/ctrl/seq/SN,
    // 15-byte request service block, Modbus payload, checksum, 0x15 end.
    out.assign(1 + v5::kHeaderBytes + v5::kRequestServiceBytes + len + 2, 0);
    const uint16_t seq = static_cast<uint16_t>(sequence_id_ & 0xFFFFu);
    const size_t written = v5::build_request(seq, logger_sn_, data, len,
                                             out.data(), out.size());
    if (written == 0) {
        out.clear();
        return false;
    }
    out.resize(written);
    sequence_id_ = static_cast<uint32_t>(sequence_id_ + 1u);
    return true;
}

bool SolarmanV5Link::parse_v5_response(const uint8_t* data, size_t len,
                                        RequestResult& out) {
    uint8_t modbus[256] = {};
    size_t modbus_len = 0;
    const uint8_t expected_seq_lo = static_cast<uint8_t>((sequence_id_ - 1u) & 0xFFu);
    const v5::ParseStatus st = v5::parse_response(data, len, expected_seq_lo, logger_sn_,
                                                  modbus, sizeof(modbus), &modbus_len);
    if (st != v5::ParseStatus::kOk) {
        out.success = false;
        out.error_message = "V5 parse error";
        out.quality = Quality::Bad;
        return false;
    }

    out.success = true;
    out.quality = Quality::Good;
    out.error_message.clear();
    out.value = static_cast<uint32_t>(0);
    out.execution_time_ms = 0;
    if (modbus_len >= 5 && modbus[1] == 0x03) {
        const uint8_t byte_count = modbus[2];
        if (byte_count >= 2 && modbus_len >= 3u + byte_count + 2u) {
            out.value = (static_cast<uint32_t>(modbus[3]) << 8) |
                        static_cast<uint32_t>(modbus[4]);
        }
    }
    return true;
}

} // namespace deye
