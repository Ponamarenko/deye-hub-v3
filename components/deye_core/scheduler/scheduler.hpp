#pragma once

#include "request.hpp"
#include <memory>
#include <vector>
#include <mutex>
#include <functional>
#include <atomic>

namespace deye {

class Scheduler {
public:
    using RequestProcessor = std::function<std::shared_ptr<Request>(const Request&)>;
    using CompletionCallback = std::function<void(const Request&, const RequestResult&)>;
    
    explicit Scheduler(size_t max_concurrent_requests = 5);
    
    // Configuration
    void set_max_concurrent_requests(size_t max);
    void set_interval(std::chrono::milliseconds interval);
    void set_request_processor(RequestProcessor processor);
    void set_completion_callback(CompletionCallback callback);
    
    // Request management
    void add_request(const Request& request);
    void add_requests(const std::vector<Request>& requests);
    void cancel_request(uint16_t address);
    void cancel_all_requests();
    
    // Control
    void tick(uint64_t now_ms);
    void process_requests(uint64_t now_ms);
    
    // For testing
    void set_running(bool running) { running_ = running; }
    
    // Destructor
    ~Scheduler() = default;
    
    // Status
    bool is_running() const;
    bool is_paused() const;
    size_t get_pending_requests_count() const;
    size_t get_executing_requests_count() const;
    size_t get_completed_requests_count() const;
    
    // Statistics
    double get_success_rate() const;
    std::chrono::milliseconds get_average_execution_time() const;
    
    // Priority management
    void set_priority(uint16_t address, Priority priority);
    Priority get_priority(uint16_t address) const;
    
    // Debug
    std::string get_status() const;
    std::vector<Request> get_all_requests() const;
    
private:
    struct RequestEntry {
        Request request;
        mutable std::chrono::steady_clock::time_point started_at;
        
        bool operator==(const RequestEntry& other) const {
            return request.address == other.request.address;
        }
    };
    
    std::vector<RequestEntry> request_queue_;
    std::vector<RequestEntry> executing_requests_;
    std::vector<Request> completed_requests_;
    std::vector<Request> failed_requests_;
    
    mutable std::mutex queue_mutex_;
    uint64_t last_tick_time_ms_ = 0;
    
    RequestProcessor request_processor_;
    CompletionCallback completion_callback_;
    
    size_t max_concurrent_requests_;
    bool running_ = false;
    bool paused_ = false;
    
    // Private methods
    void process_next_request(uint64_t now_ms);
    void complete_request(const RequestEntry& entry, const RequestResult& result);
    void complete_request_unlocked(const RequestEntry& entry, const RequestResult& result);
    
    RequestEntry* find_request_in_queue(uint16_t address);
    RequestEntry* find_request_in_executing(uint16_t address);
    
    // Priority queue management
    void sort_queue_by_priority();
    void remove_completed_from_queue();
    
    // Statistics
    std::chrono::milliseconds total_execution_time_;
    size_t total_requests_;
    size_t successful_requests_;
};

} // namespace deye