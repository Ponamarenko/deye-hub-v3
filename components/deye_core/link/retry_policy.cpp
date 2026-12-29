#include "retry_policy.hpp"
#include <cmath>
#include <cstdlib>

namespace deye {

RetryPolicy::RetryPolicy(const Config& config) : config_(config), current_attempt_(0) {
}

bool RetryPolicy::should_retry(uint32_t attempt_count) const {
    return attempt_count < config_.max_retries;
}

uint32_t RetryPolicy::get_next_delay_ms(uint32_t attempt_count) const {
    return calculate_delay_ms(attempt_count);
}

void RetryPolicy::reset() {
    current_attempt_ = 0;
}

void RetryPolicy::set_config(const Config& config) {
    config_ = config;
    reset();
}

const RetryPolicy::Config& RetryPolicy::get_config() const {
    return config_;
}

void RetryPolicy::note_timeout(uint64_t now_ms) {
    last_timeout_ms_ = now_ms;
}

bool RetryPolicy::cooldown_active(uint64_t now_ms) const {
    if (last_timeout_ms_ == 0) return false;
    return (now_ms - last_timeout_ms_) < kCooldownMs;
}

uint32_t RetryPolicy::calculate_delay_ms(uint32_t attempt_count) const {
    if (attempt_count == 0) {
        return 0;
    }

    // Calculate base delay with exponential backoff
    uint64_t delay_ms = config_.base_delay_ms;
    for (uint32_t i = 1; i < attempt_count; ++i) {
        delay_ms *= config_.backoff_multiplier;
        if (delay_ms > config_.max_delay_ms) {
            delay_ms = config_.max_delay_ms;
            break;
        }
    }

    // Add jitter (deterministic, no <random>)
    if (config_.jitter_factor > 0.0) {
        uint64_t jitter = (delay_ms * static_cast<uint64_t>(config_.jitter_factor * 100.0)) / 100;
        delay_ms += jitter;
    }

    // Clamp to max delay
    if (delay_ms > config_.max_delay_ms) {
        delay_ms = config_.max_delay_ms;
    }

    return static_cast<uint32_t>(delay_ms);
}

} // namespace deye
