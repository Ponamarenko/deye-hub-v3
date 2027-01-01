#pragma once

#include <cstdint>

namespace deye {

class TransportBudget {
public:
    struct Limits {
        uint32_t max_bytes_per_minute;      // 1KB/min
        uint32_t max_bytes_per_hour;       // 60KB/hour
        uint32_t max_bytes_per_day;        // 1.44MB/day
        uint32_t max_requests_per_minute;
        uint32_t max_requests_per_hour;
        uint32_t max_requests_per_day;

        Limits() : Limits(1024, 1024 * 60, 1024 * 60 * 24, 10, 600, 14400) {}

        Limits(uint32_t max_bytes_per_minute_, uint32_t max_bytes_per_hour_,
               uint32_t max_bytes_per_day_, uint32_t max_requests_per_minute_,
               uint32_t max_requests_per_hour_, uint32_t max_requests_per_day_)
            : max_bytes_per_minute(max_bytes_per_minute_)
            , max_bytes_per_hour(max_bytes_per_hour_)
            , max_bytes_per_day(max_bytes_per_day_)
            , max_requests_per_minute(max_requests_per_minute_)
            , max_requests_per_hour(max_requests_per_hour_)
            , max_requests_per_day(max_requests_per_day_) {}
    };

    struct Usage {
        uint32_t bytes_sent = 0;
        uint32_t bytes_received = 0;
        uint32_t requests_sent = 0;
        uint64_t last_reset_ms = 0;
    };

    explicit TransportBudget(const Limits& limits = Limits());

    bool can_send(uint32_t bytes, uint32_t requests = 1);
    bool can_receive(uint32_t bytes);
    void record_send(uint32_t bytes, uint32_t requests = 1);
    void record_receive(uint32_t bytes);
    void reset_usage();

    const Usage& get_usage() const;
    const Limits& get_limits() const;

    double get_bytes_usage_percentage() const;
    double get_requests_usage_percentage() const;

    // Called periodically to reset time-window based limits (per-minute, per-hour, per-day)
    void tick(uint64_t now_ms);

private:
    Limits limits_;
    Usage usage_;

    void check_and_reset_usage(uint64_t now_ms);
    bool is_within_budget(uint32_t bytes, uint32_t requests) const;
};

} // namespace deye
