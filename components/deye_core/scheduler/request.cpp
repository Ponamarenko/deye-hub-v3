#include "request.hpp"
#include <chrono>

namespace deye {

void Request::mark_executing() {
    status = RequestStatus::Executing;
    executed_at = std::chrono::steady_clock::now();
}

void Request::mark_completed(const RequestResult& result) {
    status = RequestStatus::Completed;
    completed_at = std::chrono::steady_clock::now();
    this->result = result;
}

void Request::mark_failed(const std::string& error) {
    status = RequestStatus::Failed;
    completed_at = std::chrono::steady_clock::now();
}

void Request::mark_cancelled() {
    status = RequestStatus::Cancelled;
    completed_at = std::chrono::steady_clock::now();
}

bool Request::is_completed() const {
    return status == RequestStatus::Completed;
}

bool Request::is_failed() const {
    return status == RequestStatus::Failed;
}

bool Request::is_cancelled() const {
    return status == RequestStatus::Cancelled;
}

const RequestResult& Request::get_result() const {
    return result;
}

std::chrono::milliseconds Request::get_execution_time() const {
    if (executed_at.time_since_epoch() == std::chrono::steady_clock::duration::zero()) {
        return std::chrono::milliseconds(0);
    }
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        completed_at - executed_at);
}

std::chrono::milliseconds Request::get_total_time() const {
    if (created_at.time_since_epoch() == std::chrono::steady_clock::duration::zero()) {
        return std::chrono::milliseconds(0);
    }
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        completed_at - created_at);
}

bool Request::operator<(const Request& other) const {
    // Higher priority values come first
    if (priority != other.priority) {
        return priority > other.priority;
    }
    
    // If same priority, older requests come first
    return created_at < other.created_at;
}

bool Request::operator>(const Request& other) const {
    return other < *this;
}

} // namespace deye