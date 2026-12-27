#include "rescan_policy.hpp"
#include <cmath>

namespace deye {

RescanPolicy::RescanPolicy(const Config& config) : config_(config), current_attempt_(0) {
}

bool RescanPolicy::should_rescan(uint32_t attempt_count) const {
    return attempt_count < config_.max_attempts;
}

uint32_t RescanPolicy::get_next_delay_ms(uint32_t attempt_count) const {
    return calculate_delay_ms(attempt_count);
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

uint32_t RescanPolicy::calculate_delay_ms(uint32_t attempt_count) const {
    if (attempt_count == 0) {
        return config_.initial_delay_ms;
    }

    // Calculate delay with exponential backoff
    double delay_ms = static_cast<double>(config_.initial_delay_ms);
    for (uint32_t i = 1; i < attempt_count; ++i) {
        delay_ms *= config_.backoff_multiplier;
        if (delay_ms > static_cast<double>(config_.max_delay_ms)) {
            delay_ms = static_cast<double>(config_.max_delay_ms);
            break;
        }
    }

    return static_cast<uint32_t>(delay_ms);
}

} // namespace deye
