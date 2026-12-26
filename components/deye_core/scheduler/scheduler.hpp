#pragma once

#include "request.hpp"
#include <memory>
#include <vector>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <functional>
#include <atomic>

namespace deye {

class Scheduler {
public:
    using RequestProcessor = std::function<std::shared_ptr<Request>(const Request&)>;
    using CompletionCallback = std::function<void(const Request&, const RequestResult&)>;
    
    explicit Scheduler(size_t max_concurrent_requests = 5, 
                      std::chrono::milliseconds interval = std::chrono::milliseconds(100));
    
    ~Scheduler();
    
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
    void start();
    void stop();
    void pause();
    void resume();
    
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
        std::shared_ptr<std::thread> thread;
        std::chrono::steady_clock::time_point started_at;
    };
    
    std::vector<RequestEntry> request_queue_;
    std::vector<RequestEntry> executing_requests_;
    std::vector<Request> completed_requests_;
    std::vector<Request> failed_requests_;
    
    mutable std::mutex queue_mutex_;
    std::condition_variable queue_cv_;
    std::condition_variable processing_cv_;
    
    RequestProcessor request_processor_;
    CompletionCallback completion_callback_;
    
    size_t max_concurrent_requests_;
    std::chrono::milliseconds interval_;
    std::atomic<bool> running_;
    std::atomic<bool> paused_;
    std::atomic<bool> should_stop_;
    
    // Worker thread
    std::thread worker_thread_;
    
    // Private methods
    void worker_loop();
    void process_next_request();
    void complete_request(const RequestEntry& entry, const RequestResult& result);
    void cleanup_completed_threads();
    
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