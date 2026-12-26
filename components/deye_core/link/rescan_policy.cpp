#include "rescan_policy.hpp"
#include <chrono>
#include <cmath>

namespace deye {

RescanPolicy::RescanPolicy(const Config& config) : config_(config), current_attempt_(0) {
}

bool RescanPolicy::should_rescan(uint32_t attempt_count) const {
    return attempt_count < config_.max_attempts;
}

std::chrono::seconds RescanPolicy::get_next_delay(uint32_t attempt_count) const {
    return calculate_delay(attempt_count);
}

void RescanPolicy::reset() {
    current_attempt_ = 0;
}

void RescanPolicy::set_config(const Config& config) {
    config_ = config;
    reset();
}

const RescanPolicy::Config& RescanPolicy::get_config() const {
    return config_;
}

std::chrono::seconds RescanPolicy::calculate_delay(uint32_t attempt_count) const {
    if (attempt_count == 0) {
        return config_.initial_delay;
    }
    
    // Calculate delay with exponential backoff
    double delay_seconds = config_.initial_delay.count();
    for (uint32_t i = 1; i < attempt_count; ++i) {
        delay_seconds *= config_.backoff_multiplier;
        if (delay_seconds > config_.max_delay.count()) {
            delay_seconds = config_.max_delay.count();
            break;
        }
    }
    
    return std::chrono::seconds(static_cast<int64_t>(delay_seconds));
}

} // namespace deye