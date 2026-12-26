#include "transport_budget.hpp"
#include <algorithm>
#include <chrono>

namespace deye {

TransportBudget::TransportBudget(const Limits& limits) : limits_(limits), usage_{} {
    usage_.last_reset = std::chrono::steady_clock::now();
}

bool TransportBudget::can_send(uint32_t bytes, uint32_t requests) {
    check_and_reset_usage();
    return is_within_budget(bytes, requests);
}

bool TransportBudget::can_receive(uint32_t bytes) {
    check_and_reset_usage();
    return (usage_.bytes_received + bytes) <= limits_.max_bytes_per_minute;
}

void TransportBudget::record_send(uint32_t bytes, uint32_t requests) {
    check_and_reset_usage();
    usage_.bytes_sent += bytes;
    usage_.requests_sent += requests;
}

void TransportBudget::record_receive(uint32_t bytes) {
    check_and_reset_usage();
    usage_.bytes_received += bytes;
}

void TransportBudget::reset_usage() {
    usage_ = Usage();
    usage_.last_reset = std::chrono::steady_clock::now();
}

const TransportBudget::Usage& TransportBudget::get_usage() const {
    return usage_;
}

const TransportBudget::Limits& TransportBudget::get_limits() const {
    return limits_;
}

double TransportBudget::get_bytes_usage_percentage() const {
    auto now = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::minutes>(now - usage_.last_reset);
    
    if (duration.count() == 0) {
        return 0.0;
    }
    
    double current_rate = usage_.bytes_sent / static_cast<double>(duration.count());
    return std::min(100.0, (current_rate / limits_.max_bytes_per_minute) * 100.0);
}

double TransportBudget::get_requests_usage_percentage() const {
    auto now = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::minutes>(now - usage_.last_reset);
    
    if (duration.count() == 0) {
        return 0.0;
    }
    
    double current_rate = usage_.requests_sent / static_cast<double>(duration.count());
    return std::min(100.0, (current_rate / limits_.max_requests_per_minute) * 100.0);
}

void TransportBudget::check_and_reset_usage() {
    auto now = std::chrono::steady_clock::now();
    auto time_since_reset = std::chrono::duration_cast<std::chrono::minutes>(now - usage_.last_reset);
    
    // Reset if we've exceeded the limits
    if (time_since_reset.count() >= 1) {  // Reset every minute
        reset_usage();
    }
}

bool TransportBudget::is_within_budget(uint32_t bytes, uint32_t requests) const {
    auto now = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::minutes>(now - usage_.last_reset);
    
    if (duration.count() == 0) {
        return true;
    }
    
    uint32_t remaining_bytes = limits_.max_bytes_per_minute - usage_.bytes_sent;
    uint32_t remaining_requests = limits_.max_requests_per_minute - usage_.requests_sent;
    
    return (bytes <= remaining_bytes) && (requests <= remaining_requests);
}

} // namespace deye