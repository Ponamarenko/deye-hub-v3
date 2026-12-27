#pragma once

#include <memory>
#include <string>
#include <vector>
#include <functional>
#include <cstdint>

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
    uint32_t timeout_ms;
    uint32_t retry_interval_ms;
    uint32_t max_retries;
    std::string device_id;
};

struct TransportResult {
    bool success;
    std::vector<uint8_t> data;
    std::string error_message;
    uint64_t timestamp_ms = 0;
};

class Transport {
public:
    using DataCallback = void (*)(const uint8_t* data, size_t len, void* user_data);
    using StatusCallback = void (*)(TransportStatus status, const char* message, void* user_data);
    
    virtual ~Transport() = default;
    
    // Connection management
    virtual bool connect(const TransportConfig& config) = 0;
    virtual bool disconnect() = 0;
    virtual bool is_connected() const = 0;
    virtual TransportStatus get_status() const = 0;
    
    // Data transmission
    virtual bool send_request(const uint8_t* request, size_t len) = 0;
    virtual bool send_request(const uint8_t* request, size_t len, uint32_t timeout_ms) = 0;
    
    // Callback management
    virtual void set_data_callback(DataCallback callback, void* user_data = nullptr) = 0;
    virtual void set_status_callback(StatusCallback callback, void* user_data = nullptr) = 0;
    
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

using TransportPtr = Transport*;

} // namespace deye
