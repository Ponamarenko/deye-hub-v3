#include "request.hpp"

namespace deye {

void Request::mark_executing(uint64_t now_ms) {
    status = RequestStatus::Executing;
    executed_at_ms = now_ms;
}

void Request::mark_completed(const RequestResult& result, uint64_t now_ms) {
    status = RequestStatus::Completed;
    completed_at_ms = now_ms;
    this->result = result;
}

void Request::mark_failed(const std::string& error, uint64_t now_ms) {
    status = RequestStatus::Failed;
    completed_at_ms = now_ms;
    this->result.success = false;
    this->result.error_message = error;
}

void Request::mark_cancelled(uint64_t now_ms) {
    status = RequestStatus::Cancelled;
    completed_at_ms = now_ms;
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

uint32_t Request::get_execution_time_ms() const {
    if (executed_at_ms == 0) {
        return 0;
    }
    return static_cast<uint32_t>(completed_at_ms - executed_at_ms);
}

uint32_t Request::get_total_time_ms() const {
    if (created_at_ms == 0) {
        return 0;
    }
    return static_cast<uint32_t>(completed_at_ms - created_at_ms);
}

bool Request::operator<(const Request& other) const {
    // Higher priority values come first
    if (priority != other.priority) {
        return priority > other.priority;
    }

    // If same priority, older requests come first
    return created_at_ms < other.created_at_ms;
}

bool Request::operator>(const Request& other) const {
    return other < *this;
}

} // namespace deye
