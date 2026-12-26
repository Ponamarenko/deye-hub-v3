#pragma once

#include <cstdint>
#include <chrono>
#include <memory>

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
        
        Limits() : max_bytes_per_minute(1024), max_bytes_per_hour(1024 * 60),
                  max_bytes_per_day(1024 * 60 * 24), max_requests_per_minute(10),
                  max_requests_per_hour(600), max_requests_per_day(14400) {}
    };
    
    struct Usage {
        uint32_t bytes_sent = 0;
        uint32_t bytes_received = 0;
        uint32_t requests_sent = 0;
        std::chrono::steady_clock::time_point last_reset;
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
    
private:
    Limits limits_;
    Usage usage_;
    
    void check_and_reset_usage();
    bool is_within_budget(uint32_t bytes, uint32_t requests) const;
};

} // namespace deye