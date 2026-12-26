#pragma once

#include <chrono>
#include <cstdint>
#include <memory>

namespace deye {

class RetryPolicy {
public:
    struct Config {
        uint32_t max_retries = 3;
        std::chrono::milliseconds base_delay = std::chrono::milliseconds(1000);
        std::chrono::milliseconds max_delay = std::chrono::milliseconds(30000);
        double jitter_factor = 0.1;
        uint32_t backoff_multiplier = 2;
    };
    
    explicit RetryPolicy(const Config& config = Config());
    
    bool should_retry(uint32_t attempt_count) const;
    std::chrono::milliseconds get_next_delay(uint32_t attempt_count) const;
    void reset();
    void set_config(const Config& config);
    
    const Config& get_config() const;
    
private:
    Config config_;
    uint32_t current_attempt_;
    
    std::chrono::milliseconds calculate_delay(uint32_t attempt_count) const;
};

} // namespace deye