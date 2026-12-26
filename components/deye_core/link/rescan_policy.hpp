#pragma once

#include <chrono>
#include <cstdint>
#include <memory>

namespace deye {

class RescanPolicy {
public:
    struct Config {
        std::chrono::seconds initial_delay;
        std::chrono::seconds max_delay;
        double backoff_multiplier;
        uint32_t max_attempts;
        
        Config() : initial_delay(std::chrono::seconds(30)), max_delay(std::chrono::seconds(3600)),
                   backoff_multiplier(1.5), max_attempts(10) {}
    };
    
    explicit RescanPolicy(const Config& config = Config());
    
    bool should_rescan(uint32_t attempt_count) const;
    std::chrono::seconds get_next_delay(uint32_t attempt_count) const;
    void reset();
    void set_config(const Config& config);
    
    const Config& get_config() const;
    
private:
    Config config_;
    uint32_t current_attempt_;
    
    std::chrono::seconds calculate_delay(uint32_t attempt_count) const;
};

} // namespace deye