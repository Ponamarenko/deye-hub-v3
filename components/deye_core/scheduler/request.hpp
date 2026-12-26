#pragma once

#include <cstdint>
#include <string>
#include <chrono>
#include <variant>
#include <functional>
#include "../store/register_value.hpp"
#include <memory>

namespace deye {

enum class Priority {
    Low = 0,
    Normal = 1,
    High = 2,
    Critical = 3
};

enum class RequestStatus {
    Pending,
    Executing,
    Completed,
    Failed,
    Cancelled
};

struct RequestResult {
    bool success;
    std::variant<float, uint32_t, bool> value;
    deye::Quality quality;
    std::string error_message;
    std::chrono::steady_clock::time_point execution_time;
    
    template<typename T>
    T get_value() const {
        return std::get<T>(value);
    }
};

struct Request {
    uint16_t address;
    Priority priority;
    RequestStatus status;
    std::chrono::steady_clock::time_point created_at;
    std::chrono::steady_clock::time_point executed_at;
    std::chrono::steady_clock::time_point completed_at;
    RequestResult result;
    uint32_t retry_count;
    std::string description;
    
    Request(uint16_t addr, Priority prio = Priority::Normal, 
           const std::string& desc = "")
        : address(addr), priority(prio), status(RequestStatus::Pending),
          created_at(std::chrono::steady_clock::now()), retry_count(0),
          description(desc) {}
    
    void mark_executing();
    void mark_completed(const RequestResult& result);
    void mark_failed(const std::string& error);
    void mark_cancelled();
    
    bool is_completed() const;
    bool is_failed() const;
    bool is_cancelled() const;
    
    const RequestResult& get_result() const;
    
    std::chrono::milliseconds get_execution_time() const;
    std::chrono::milliseconds get_total_time() const;
    
    // Priority comparison
    bool operator<(const Request& other) const;
    bool operator>(const Request& other) const;
};

using RequestCallback = std::function<void(const Request&)>;
using RequestResultCallback = std::function<void(uint16_t, const RequestResult&)>;

} // namespace deye