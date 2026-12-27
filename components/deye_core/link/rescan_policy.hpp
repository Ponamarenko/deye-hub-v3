#pragma once

#include <cstdint>

namespace deye {

class RescanPolicy {
public:
    struct Config {
        uint32_t initial_delay_ms;
        uint32_t max_delay_ms;
        double backoff_multiplier;
        uint32_t max_attempts;

        Config() : initial_delay_ms(30000), max_delay_ms(3600000),
                   backoff_multiplier(1.5), max_attempts(10) {}
    };

    explicit RescanPolicy(const Config& config = Config());

    bool should_rescan(uint32_t attempt_count) const;
    uint32_t get_next_delay_ms(uint32_t attempt_count) const;
    void reset();
    void set_config(const Config& config);

    const Config& get_config() const;

private:
    Config config_;
    uint32_t current_attempt_;

    uint32_t calculate_delay_ms(uint32_t attempt_count) const;
};

} // namespace deye
