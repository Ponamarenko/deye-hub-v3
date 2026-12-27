#include "solarman_v5_link.hpp"
#include <cstring>
#include <algorithm>

namespace deye {

SolarmanV5Link::SolarmanV5Link(RetryPolicy* retry_policy, TransportBudget* budget,
                               const std::string& device_id)
    : fsm_(retry_policy)
    , retry_policy_(retry_policy)
    , budget_(budget)
    , device_id_(device_id) {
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

void SolarmanV5Link::tick(uint64_t /*now_ms*/) {
    // FSM-driven periodic processing
}

bool SolarmanV5Link::send_frame(const uint8_t* data, size_t len) {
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

    // В реальной прошивке здесь будет вызов IStream::write(frame)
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

const std::string& SolarmanV5Link::device_id() const {
    return device_id_;
}

bool SolarmanV5Link::build_v5_request(const uint8_t* data, size_t len,
                                       std::vector<uint8_t>& out) {
    // Solarman V5 frame: header(0xAA 0x55) + length + seq + data + crc + footer(0x0D 0x0A)
    if (len > 255) {
        return false;
    }

    out.clear();
    out.reserve(len + 10);

    // Header
    out.push_back(0xAA);
    out.push_back(0x55);

    // Length (little-endian)
    uint16_t frame_len = static_cast<uint16_t>(len + 6);
    out.push_back(static_cast<uint8_t>(frame_len & 0xFF));
    out.push_back(static_cast<uint8_t>((frame_len >> 8) & 0xFF));

    // Sequence
    out.push_back(static_cast<uint8_t>(sequence_id_ & 0xFF));
    sequence_id_++;

    // Data
    for (size_t i = 0; i < len; i++) {
        out.push_back(data[i]);
    }

    // CRC16 (simple sum for stub)
    uint16_t crc = 0;
    for (size_t i = 2; i < out.size(); i++) {
        crc += out[i];
    }
    out.push_back(static_cast<uint8_t>(crc & 0xFF));
    out.push_back(static_cast<uint8_t>((crc >> 8) & 0xFF));

    // Footer
    out.push_back(0x0D);
    out.push_back(0x0A);

    return true;
}

bool SolarmanV5Link::parse_v5_response(const uint8_t* data, size_t len,
                                        RequestResult& out) {
    if (len < 8) {
        out.success = false;
        out.error_message = "Frame too short";
        out.quality = Quality::Bad;
        return false;
    }

    // Minimal V5 response validation: header 0xAA 0x55
    if (data[0] != 0xAA || data[1] != 0x55) {
        out.success = false;
        out.error_message = "Invalid header";
        out.quality = Quality::Bad;
        return false;
    }

    out.success = true;
    out.quality = Quality::Good;
    out.error_message.clear();
    out.value = static_cast<uint32_t>(0);
    out.execution_time_ms = 0;
    return true;
}

} // namespace deye
