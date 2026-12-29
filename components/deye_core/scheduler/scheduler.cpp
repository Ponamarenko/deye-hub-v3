#include "scheduler.hpp"
#include <algorithm>
#include <sstream>

namespace deye {

Scheduler::Scheduler(size_t max_concurrent_requests)
    : max_concurrent_requests_(max_concurrent_requests) {
}

void Scheduler::set_max_concurrent_requests(size_t max) {
    max_concurrent_requests_ = max;
}

void Scheduler::set_interval(uint32_t interval_ms) {
    interval_ms_ = interval_ms;
}

void Scheduler::set_request_processor(RequestProcessor processor) {
    request_processor_ = processor;
}

void Scheduler::set_completion_callback(CompletionCallback callback) {
    completion_callback_ = callback;
}

SchedulerError Scheduler::add_request(const Request& request) {
    if (request_queue_.size() >= 64) {
        return SchedulerError::QueueFull;
    }
    RequestEntry entry{request, 0};
    request_queue_.push_back(entry);
    sort_queue_by_priority();
    return SchedulerError::None;
}

SchedulerError Scheduler::add_requests(const Request* requests, size_t count) {
    for (size_t i = 0; i < count; i++) {
        SchedulerError err = add_request(requests[i]);
        if (err != SchedulerError::None) {
            return err;
        }
    }
    return SchedulerError::None;
}

SchedulerError Scheduler::cancel_request(uint16_t address) {
    // Remove from queue
    auto it = std::remove_if(request_queue_.begin(), request_queue_.end(),
        [address](const RequestEntry& entry) {
            return entry.request.address == address;
        });
    if (it != request_queue_.end()) {
        request_queue_.erase(it, request_queue_.end());
    }

    // Remove from executing
    it = std::remove_if(executing_requests_.begin(), executing_requests_.end(),
        [address](const RequestEntry& entry) {
            return entry.request.address == address;
        });
    if (it != executing_requests_.end()) {
        executing_requests_.erase(it, executing_requests_.end());
    }

    return SchedulerError::None;
}

SchedulerError Scheduler::cancel_all_requests() {
    // Cancel all in queue
    for (auto& entry : request_queue_) {
        entry.request.mark_cancelled(0);
    }
    request_queue_.clear();

    // Cancel all executing
    for (auto& entry : executing_requests_) {
        entry.request.mark_cancelled(0);
    }
    executing_requests_.clear();

    return SchedulerError::None;
}

void Scheduler::tick(uint64_t now_ms) {
    if (!running_) {
        return;
    }

    process_requests(now_ms);
}

void Scheduler::process_requests(uint64_t now_ms) {
    // Check if we can start more requests
    if (executing_requests_.size() >= max_concurrent_requests_) {
        return;
    }

    // Find the first due request (respecting per-request next_request_ms)
    auto it = request_queue_.begin();
    while (it != request_queue_.end()) {
        if (it->request.interval_ms > 0 && now_ms < it->request.next_request_ms) {
            ++it;  // not due yet
            continue;
        }
        break;
    }

    if (it == request_queue_.end()) {
        return;
    }

    RequestEntry entry = *it;
    request_queue_.erase(it);

    // Process request synchronously (no threads)
    entry.started_at_ms = now_ms;
    entry.request.mark_executing(now_ms);

    RequestResult result;
    result.success = false;
    result.execution_time_ms = 0;

    if (request_processor_) {
        if (request_processor_(entry.request, result)) {
            entry.request.mark_completed(result, now_ms);

            // Reschedule if this is a repeating request
            if (entry.request.interval_ms > 0) {
                entry.request.next_request_ms = now_ms + entry.request.interval_ms;
                entry.request.status = RequestStatus::Pending;
                entry.request.executed_at_ms = 0;
                entry.request.completed_at_ms = 0;
                // Re-insert into queue (will be sorted by priority)
                request_queue_.push_back(entry);
                sort_queue_by_priority();
            }
            complete_request(entry, result);
        } else {
            entry.request.mark_failed(result.error_message, now_ms);
            // Reschedule failed repeating requests too
            if (entry.request.interval_ms > 0) {
                entry.request.next_request_ms = now_ms + entry.request.interval_ms;
                entry.request.status = RequestStatus::Pending;
                entry.request.executed_at_ms = 0;
                entry.request.completed_at_ms = 0;
                request_queue_.push_back(entry);
                sort_queue_by_priority();
            }
            complete_request(entry, result);
        }
    } else {
        // No processor: mark as completed with default result
        result.success = true;
        entry.request.mark_completed(result, now_ms);
        if (entry.request.interval_ms > 0) {
            entry.request.next_request_ms = now_ms + entry.request.interval_ms;
            entry.request.status = RequestStatus::Pending;
            entry.request.executed_at_ms = 0;
            entry.request.completed_at_ms = 0;
            request_queue_.push_back(entry);
            sort_queue_by_priority();
        }
        complete_request(entry, result);
    }
}

void Scheduler::complete_request(const RequestEntry& entry, const RequestResult& result) {
    // Update statistics
    total_requests_++;
    if (result.success) {
        successful_requests_++;
        uint64_t exec_ms = result.execution_time_ms;
        total_execution_time_ms_ += exec_ms;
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

size_t Scheduler::get_completed_requests_count() const {
    return completed_requests_.size() + failed_requests_.size();
}

double Scheduler::get_success_rate() const {
    if (total_requests_ == 0) {
        return 0.0;
    }
    return static_cast<double>(successful_requests_) / static_cast<double>(total_requests_);
}

uint32_t Scheduler::get_average_execution_time_ms() const {
    if (successful_requests_ == 0) {
        return 0;
    }
    return static_cast<uint32_t>(total_execution_time_ms_ / successful_requests_);
}

SchedulerError Scheduler::set_priority(uint16_t address, Priority priority) {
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
    return SchedulerError::None;
}

Priority Scheduler::get_priority(uint16_t address) const {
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
    ss << "  Avg Execution Time: " << get_average_execution_time_ms() << "ms\n";
    return ss.str();
}

std::vector<Request> Scheduler::get_all_requests() const {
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
