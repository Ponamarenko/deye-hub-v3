#pragma once

#include <memory>
#include <string>
#include <variant>
#include <chrono>
#include <vector>
#include <functional>

namespace deye {

enum class TransportType {
    SolarmanV5,
    ModbusRTU
};

enum class TransportStatus {
    Disconnected,
    Connecting,
    Connected,
    Error
};

struct TransportConfig {
    std::string host;
    uint16_t port;
    std::chrono::milliseconds timeout;
    std::chrono::milliseconds retry_interval;
    uint32_t max_retries;
    std::string device_id;
};

struct TransportResult {
    bool success;
    std::vector<uint8_t> data;
    std::string error_message;
    std::chrono::steady_clock::time_point timestamp;
};

class Transport {
public:
    using DataCallback = std::function<void(const std::vector<uint8_t>&)>;
    using StatusCallback = std::function<void(TransportStatus, const std::string&)>;
    
    virtual ~Transport() = default;
    
    // Connection management
    virtual bool connect(const TransportConfig& config) = 0;
    virtual bool disconnect() = 0;
    virtual bool is_connected() const = 0;
    virtual TransportStatus get_status() const = 0;
    
    // Data transmission
    virtual TransportResult send_request(const std::vector<uint8_t>& request) = 0;
    virtual TransportResult send_request(const std::vector<uint8_t>& request, 
                                       std::chrono::milliseconds timeout) = 0;
    
    // Callback management
    virtual void set_data_callback(DataCallback callback) = 0;
    virtual void set_status_callback(StatusCallback callback) = 0;
    
    // Configuration
    virtual void set_config(const TransportConfig& config) = 0;
    virtual const TransportConfig& get_config() const = 0;
    
    // Statistics
    virtual uint32_t get_bytes_sent() const = 0;
    virtual uint32_t get_bytes_received() const = 0;
    virtual uint32_t get_requests_sent() const = 0;
    virtual uint32_t get_requests_failed() const = 0;
    
    // Debug
    virtual std::string get_status_string() const = 0;
    virtual void reset_statistics() = 0;
};

using TransportPtr = std::shared_ptr<Transport>;

} // namespace deye