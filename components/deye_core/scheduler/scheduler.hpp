#pragma once

#include "request.hpp"
#include <cstddef>
#include <cstdint>
#include <vector>
#include <string>
#include <functional>

namespace deye {

enum class SchedulerError {
    None,
    QueueFull,
    NotFound,
    NotRunning,
};

class Scheduler {
public:
    using RequestProcessor = std::function<bool(const Request&, RequestResult&)>;
    using CompletionCallback = std::function<void(const Request&, const RequestResult&)>;

    explicit Scheduler(size_t max_concurrent_requests = 5);

    // Configuration
    void set_max_concurrent_requests(size_t max);
    void set_interval(uint32_t interval_ms);
    void set_request_processor(RequestProcessor processor);
    void set_completion_callback(CompletionCallback callback);

    // Request management — HAL pushes requests into this queue externally
    SchedulerError add_request(const Request& request);
    SchedulerError add_requests(const Request* requests, size_t count);
    SchedulerError cancel_request(uint16_t address);
    SchedulerError cancel_all_requests();

    // Control — called by HAL tick loop with monotonic ms
    void tick(uint64_t now_ms);
    void process_requests(uint64_t now_ms);

    // For testing
    void set_running(bool running) { running_ = running; }

    // Destructor
    ~Scheduler() = default;

    // Status (const, no locks — single-threaded HAL context)
    bool is_running() const { return running_; }
    bool is_paused() const { return paused_; }
    size_t get_pending_requests_count() const { return request_queue_.size(); }
    size_t get_executing_requests_count() const { return executing_requests_.size(); }
    size_t get_completed_requests_count() const;

    // Statistics
    double get_success_rate() const;
    uint32_t get_average_execution_time_ms() const;

    // Priority management
    SchedulerError set_priority(uint16_t address, Priority priority);
    Priority get_priority(uint16_t address) const;

    // Debug
    std::string get_status() const;
    std::vector<Request> get_all_requests() const;

private:
    struct RequestEntry {
        Request request;
        uint64_t started_at_ms = 0;

        bool operator==(const RequestEntry& other) const {
            return request.address == other.request.address;
        }
    };

    std::vector<RequestEntry> request_queue_;
    std::vector<RequestEntry> executing_requests_;
    std::vector<Request> completed_requests_;
    std::vector<Request> failed_requests_;

    uint64_t last_tick_time_ms_ = 0;
    uint32_t interval_ms_ = 100;

    RequestProcessor request_processor_;
    CompletionCallback completion_callback_;

    size_t max_concurrent_requests_;
    bool running_ = false;
    bool paused_ = false;

    // Statistics
    uint64_t total_execution_time_ms_ = 0;
    size_t total_requests_ = 0;
    size_t successful_requests_ = 0;

    // Private methods (no locks — single-threaded HAL context)
    void sort_queue_by_priority();
    void remove_completed_from_queue();
    void complete_request(const RequestEntry& entry, const RequestResult& result);
};

} // namespace deye
