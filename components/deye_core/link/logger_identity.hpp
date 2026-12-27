#pragma once

#include <string>
#include <memory>

namespace deye {

class LoggerIdentity {
public:
    explicit LoggerIdentity(const std::string& device_id = "");
    
    void set_device_id(const std::string& device_id);
    std::string get_device_id() const;
    
    std::string generate_request_id();
    std::string get_session_id() const;
    
    void reset_session();
    
private:
    std::string device_id_;
    std::string session_id_;
    uint32_t request_counter_;
    
    std::string generate_uuid();
};

} // namespace deye