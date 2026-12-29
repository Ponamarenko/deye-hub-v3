#pragma once

#include <cstdint>
#include <string>
#include <variant>
#include <functional>
#include "../store/register_value.hpp"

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
    bool success = false;
    std::variant<float, uint32_t, bool> value;
    deye::Quality quality = Quality::Bad;
    std::string error_message;
    uint64_t execution_time_ms = 0;

    template<typename T>
    T get_value() const {
        return std::get<T>(value);
    }
};

struct Request {
    uint16_t address;
    Priority priority;
    RequestStatus status;
    uint64_t created_at_ms = 0;
    uint64_t executed_at_ms = 0;
    uint64_t completed_at_ms = 0;
    uint64_t next_request_ms = 0;   // next time this request may be executed
    uint32_t interval_ms = 0;       // poll interval (0 = one-shot)
    RequestResult result;
    uint32_t retry_count = 0;
    std::string description;

    Request(uint16_t addr, Priority prio = Priority::Normal,
           const std::string& desc = "")
        : address(addr), priority(prio), status(RequestStatus::Pending),
          retry_count(0), description(desc) {}

    void mark_executing(uint64_t now_ms);
    void mark_completed(const RequestResult& result, uint64_t now_ms);
    void mark_failed(const std::string& error, uint64_t now_ms);
    void mark_cancelled(uint64_t now_ms);

    bool is_completed() const;
    bool is_failed() const;
    bool is_cancelled() const;

    const RequestResult& get_result() const;

    uint32_t get_execution_time_ms() const;
    uint32_t get_total_time_ms() const;

    // Priority comparison
    bool operator<(const Request& other) const;
    bool operator>(const Request& other) const;
};

using RequestCallback = std::function<void(const Request&)>;
using RequestResultCallback = std::function<void(uint16_t, const RequestResult&)>;

} // namespace deye
