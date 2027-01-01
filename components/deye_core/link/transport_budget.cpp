#include "transport_budget.hpp"
#include <algorithm>

namespace deye {

TransportBudget::TransportBudget(const Limits& limits) : limits_(limits), usage_{} {
    usage_.last_reset_ms = 0;
}

bool TransportBudget::can_send(uint32_t bytes, uint32_t requests) {
    return is_within_budget(bytes, requests);
}

bool TransportBudget::can_receive(uint32_t bytes) {
    return (usage_.bytes_received + bytes) <= limits_.max_bytes_per_minute;
}

void TransportBudget::record_send(uint32_t bytes, uint32_t requests) {
    usage_.bytes_sent += bytes;
    usage_.requests_sent += requests;
}

void TransportBudget::record_receive(uint32_t bytes) {
    usage_.bytes_received += bytes;
}

void TransportBudget::reset_usage() {
    usage_ = Usage();
    usage_.last_reset_ms = 0;
}

const TransportBudget::Usage& TransportBudget::get_usage() const {
    return usage_;
}

const TransportBudget::Limits& TransportBudget::get_limits() const {
    return limits_;
}

double TransportBudget::get_bytes_usage_percentage() const {
    return 0.0;
}

double TransportBudget::get_requests_usage_percentage() const {
    return 0.0;
}

void TransportBudget::check_and_reset_usage(uint64_t now_ms) {
    // Reset if we've exceeded the limits (1 minute window)
    if (now_ms - usage_.last_reset_ms >= 60000) {
        reset_usage();
        usage_.last_reset_ms = now_ms;
    }
}

bool TransportBudget::is_within_budget(uint32_t bytes, uint32_t requests) const {
    uint32_t remaining_bytes = limits_.max_bytes_per_minute - usage_.bytes_sent;
    uint32_t remaining_requests = limits_.max_requests_per_minute - usage_.requests_sent;

    return (bytes <= remaining_bytes) && (requests <= remaining_requests);
}

void TransportBudget::tick(uint64_t now_ms) {
    check_and_reset_usage(now_ms);
}

} // namespace deye
