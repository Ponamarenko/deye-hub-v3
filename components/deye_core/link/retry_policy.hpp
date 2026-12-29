#pragma once

#include <cstdint>
#include <memory>

namespace deye {

class RetryPolicy {
public:
    struct Config {
        uint32_t max_retries;
        uint32_t base_delay_ms;
        uint32_t max_delay_ms;
        double jitter_factor;
        uint32_t backoff_multiplier;

        Config() : Config(3, 1000, 30000, 0.1, 2) {}

        Config(uint32_t max_retries_, uint32_t base_delay_ms_,
               uint32_t max_delay_ms_, double jitter_factor_,
               uint32_t backoff_multiplier_)
            : max_retries(max_retries_)
            , base_delay_ms(base_delay_ms_)
            , max_delay_ms(max_delay_ms_)
            , jitter_factor(jitter_factor_)
            , backoff_multiplier(backoff_multiplier_) {}
    };

    explicit RetryPolicy(const Config& config = Config());

    bool should_retry(uint32_t attempt_count) const;
    uint32_t get_next_delay_ms(uint32_t attempt_count) const;
    void reset();
    void set_config(const Config& config);

    const Config& get_config() const;

    // Record that a timeout occurred at now_ms (for cooldown tracking).
    void note_timeout(uint64_t now_ms);

    // Is the cooldown still active at now_ms? Returns true if a new attempt
    // should not be made yet (adapted from v1.7.x RetryPolicy).
    bool cooldown_active(uint64_t now_ms) const;

private:
    Config config_;
    uint32_t current_attempt_;
    uint64_t last_timeout_ms_ = 0;

    static constexpr uint64_t kCooldownMs = 1000;

    uint32_t calculate_delay_ms(uint32_t attempt_count) const;
};

} // namespace deye
