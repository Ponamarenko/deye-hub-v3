#include "logger_identity.hpp"
#include <random>
#include <chrono>
#include <sstream>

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
    std::stringstream ss;
    ss << device_id_ << "-" << std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count() << "-" << ++request_counter_;
    return ss.str();
}

std::string LoggerIdentity::get_session_id() const {
    return session_id_;
}

void LoggerIdentity::reset_session() {
    session_id_ = generate_uuid();
    request_counter_ = 0;
}

std::string LoggerIdentity::generate_uuid() {
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dis(0, 15);
    const char hex[] = "0123456789abcdef";
    
    std::string uuid;
    uuid.reserve(36);
    
    for (int i = 0; i < 36; ++i) {
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            uuid += '-';
        } else {
            uuid += hex[dis(gen)];
        }
    }
    
    return uuid;
}

} // namespace deye