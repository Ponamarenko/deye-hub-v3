#include "logger_identity.hpp"
#include <cstdint>
#include <cstring>

namespace deye {

LoggerIdentity::LoggerIdentity(const std::string& device_id) 
    : device_id_(device_id), request_counter_(0) {
    reset_session();
}

void LoggerIdentity::set_device_id(const std::string& device_id) {
    device_id_ = device_id;
}

std::string LoggerIdentity::get_device_id() const {
    return device_id_;
}

std::string LoggerIdentity::generate_request_id() {
    std::string id = device_id_;
    id += "-";
    id += std::to_string(++request_counter_);
    return id;
}

std::string LoggerIdentity::get_session_id() const {
    return session_id_;
}

void LoggerIdentity::reset_session() {
    session_id_ = "session_" + device_id_ + "_" + std::to_string(request_counter_);
    request_counter_ = 0;
}

std::string LoggerIdentity::generate_uuid() {
    return "uuid-" + device_id_ + "-" + std::to_string(request_counter_);
}

} // namespace deye
