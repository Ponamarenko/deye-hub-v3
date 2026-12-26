#include "scheduler.hpp"
#include <algorithm>
#include <chrono>
#include <sstream>

namespace deye {

Scheduler::Scheduler(size_t max_concurrent_requests)
    : max_concurrent_requests_(max_concurrent_requests)
    , total_execution_time_(0)
    , total_requests_(0)
    , successful_requests_(0) {
}

void Scheduler::set_max_concurrent_requests(size_t max) {
    max_concurrent_requests_ = max;
}

void Scheduler::set_request_processor(RequestProcessor processor) {
    request_processor_ = processor;
}

void Scheduler::set_completion_callback(CompletionCallback callback) {
    completion_callback_ = callback;
}

void Scheduler::add_request(const Request& request) {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    RequestEntry entry{request, std::chrono::steady_clock::now()};
    request_queue_.push_back(entry);
    sort_queue_by_priority();
}

void Scheduler::add_requests(const std::vector<Request>& requests) {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    for (const auto& request : requests) {
        RequestEntry entry{request, std::chrono::steady_clock::now()};
        request_queue_.push_back(entry);
    }
    sort_queue_by_priority();
}

void Scheduler::cancel_request(uint16_t address) {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    
    // Remove from queue
    auto it = std::remove_if(request_queue_.begin(), request_queue_.end(),
        [address](const RequestEntry& entry) {
            return entry.request.address == address;
        });
    request_queue_.erase(it, request_queue_.end());
    
    // Remove from executing
    it = std::remove_if(executing_requests_.begin(), executing_requests_.end(),
        [address](const RequestEntry& entry) {
            return entry.request.address == address;
        });
    executing_requests_.erase(it, executing_requests_.end());
}

void Scheduler::cancel_all_requests() {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    
    // Cancel all in queue
    for (auto& entry : request_queue_) {
        entry.request.mark_cancelled();
    }
    request_queue_.clear();
    
    // Cancel all executing
    for (auto& entry : executing_requests_) {
        entry.request.mark_cancelled();
    }
    executing_requests_.clear();
}

void Scheduler::tick(uint64_t now_ms) {
    if (!running_) {
        return;
    }
    
    // Process requests at interval
    if (now_ms - last_tick_time_ms_ >= 100) { // 100ms interval
        process_requests(now_ms);
        last_tick_time_ms_ = now_ms;
    }
}

void Scheduler::process_requests(uint64_t now_ms) {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    
    // Check if we can start more requests
    if (executing_requests_.size() >= max_concurrent_requests_) {
        return;
    }
    
    // Get next request from queue
    if (request_queue_.empty()) {
        return;
    }
    
    RequestEntry entry = request_queue_.front();
    request_queue_.erase(request_queue_.begin());
    
    // Process request synchronously (no threads)
    entry.started_at = std::chrono::steady_clock::now();
    
    try {
        if (request_processor_) {
            auto processed = request_processor_(entry.request);
            
            // Mark entry.request as completed with result from processed request
            RequestResult result;
            result.success = processed->is_completed();
            result.execution_time = std::chrono::steady_clock::now();
            
            if (processed->is_completed()) {
                result.quality = processed->get_result().quality;
                result.value = processed->get_result().value;
            } else {
                result.success = false;
                result.error_message = "Request not completed by processor";
            }
            
            entry.request.mark_completed(result);
            
            complete_request_unlocked(entry, entry.request.get_result());
        }
    } catch (const std::exception& e) {
        RequestResult result;
        result.success = false;
        result.error_message = e.what();
        result.execution_time = std::chrono::steady_clock::now();
        entry.request.mark_failed(e.what());
        complete_request_unlocked(entry, entry.request.get_result());
    }
}

void Scheduler::complete_request_unlocked(const RequestEntry& entry, const RequestResult& result) {
    // Update statistics
    total_requests_++;
    if (result.success) {
        successful_requests_++;
        total_execution_time_ += std::chrono::duration_cast<std::chrono::milliseconds>(
            result.execution_time - entry.started_at);
    }

    // Move to appropriate list
    if (result.success) {
        completed_requests_.push_back(entry.request);
    } else {
        failed_requests_.push_back(entry.request);
    }

    // Remove from executing
    auto it = std::find(executing_requests_.begin(), executing_requests_.end(), entry);
    if (it != executing_requests_.end()) {
        executing_requests_.erase(it);
    }

    // Call completion callback
    if (completion_callback_) {
        completion_callback_(entry.request, result);
    }
}

bool Scheduler::is_running() const {
    return running_;
}

bool Scheduler::is_paused() const {
    return paused_;
}

size_t Scheduler::get_pending_requests_count() const {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    return request_queue_.size();
}

size_t Scheduler::get_executing_requests_count() const {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    return executing_requests_.size();
}

size_t Scheduler::get_completed_requests_count() const {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    return completed_requests_.size() + failed_requests_.size();
}

double Scheduler::get_success_rate() const {
    if (total_requests_ == 0) {
        return 0.0;
    }
    return static_cast<double>(successful_requests_) / total_requests_;
}

std::chrono::milliseconds Scheduler::get_average_execution_time() const {
    if (successful_requests_ == 0) {
        return std::chrono::milliseconds(0);
    }
    return total_execution_time_ / successful_requests_;
}

void Scheduler::set_priority(uint16_t address, Priority priority) {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    
    // Update in queue
    for (auto& entry : request_queue_) {
        if (entry.request.address == address) {
            entry.request.priority = priority;
            break;
        }
    }
    
    // Update in executing
    for (auto& entry : executing_requests_) {
        if (entry.request.address == address) {
            entry.request.priority = priority;
            break;
        }
    }
    
    sort_queue_by_priority();
}

Priority Scheduler::get_priority(uint16_t address) const {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    
    // Search in queue
    for (const auto& entry : request_queue_) {
        if (entry.request.address == address) {
            return entry.request.priority;
        }
    }
    
    // Search in executing
    for (const auto& entry : executing_requests_) {
        if (entry.request.address == address) {
            return entry.request.priority;
        }
    }
    
    return Priority::Normal;
}

std::string Scheduler::get_status() const {
    std::stringstream ss;
    ss << "Scheduler Status:\n";
    ss << "  Running: " << (running_ ? "Yes" : "No") << "\n";
    ss << "  Paused: " << (paused_ ? "Yes" : "No") << "\n";
    ss << "  Pending: " << get_pending_requests_count() << "\n";
    ss << "  Executing: " << get_executing_requests_count() << "\n";
    ss << "  Completed: " << get_completed_requests_count() << "\n";
    ss << "  Success Rate: " << get_success_rate() * 100.0 << "%\n";
    ss << "  Avg Execution Time: " << get_average_execution_time().count() << "ms\n";
    return ss.str();
}

std::vector<Request> Scheduler::get_all_requests() const {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    
    std::vector<Request> all_requests;
    
    // Add pending requests
    for (const auto& entry : request_queue_) {
        all_requests.push_back(entry.request);
    }
    
    // Add executing requests
    for (const auto& entry : executing_requests_) {
        all_requests.push_back(entry.request);
    }
    
    // Add completed requests
    for (const auto& request : completed_requests_) {
        all_requests.push_back(request);
    }
    
    // Add failed requests
    for (const auto& request : failed_requests_) {
        all_requests.push_back(request);
    }
    
    return all_requests;
}

void Scheduler::sort_queue_by_priority() {
    std::sort(request_queue_.begin(), request_queue_.end(),
        [](const RequestEntry& a, const RequestEntry& b) {
            return a.request < b.request;
        });
}

void Scheduler::remove_completed_from_queue() {
    auto it = std::remove_if(request_queue_.begin(), request_queue_.end(),
        [](const RequestEntry& entry) {
            return entry.request.is_completed();
        });
    request_queue_.erase(it, request_queue_.end());
}

} // namespace deye