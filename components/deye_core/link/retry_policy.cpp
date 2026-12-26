#include "retry_policy.hpp"
#include <chrono>
#include <random>
#include <cmath>

namespace deye {

RetryPolicy::RetryPolicy(const Config& config) : config_(config), current_attempt_(0) {
}

bool RetryPolicy::should_retry(uint32_t attempt_count) const {
    return attempt_count < config_.max_retries;
}

std::chrono::milliseconds RetryPolicy::get_next_delay(uint32_t attempt_count) const {
    return calculate_delay(attempt_count);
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

std::chrono::milliseconds RetryPolicy::calculate_delay(uint32_t attempt_count) const {
    if (attempt_count == 0) {
        return std::chrono::milliseconds(0);
    }
    
    // Calculate base delay with exponential backoff
    uint64_t delay_ms = config_.base_delay.count();
    for (uint32_t i = 1; i < attempt_count; ++i) {
        delay_ms *= config_.backoff_multiplier;
        if (delay_ms > config_.max_delay.count()) {
            delay_ms = config_.max_delay.count();
            break;
        }
    }
    
    // Add jitter
    if (config_.jitter_factor > 0.0) {
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<uint64_t> jitter_dist(0, 
            static_cast<uint64_t>(delay_ms * config_.jitter_factor));
        
        uint64_t jitter = jitter_dist(gen);
        delay_ms += jitter;
    }
    
    // Clamp to max delay
    if (delay_ms > config_.max_delay.count()) {
        delay_ms = config_.max_delay.count();
    }
    
    return std::chrono::milliseconds(static_cast<int64_t>(delay_ms));
}

} // namespace deye