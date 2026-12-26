#pragma once

#include <memory>
#include <string>
#include <vector>
#include <map>
#include <functional>

namespace deye {

class Lsw5Simulator {
public:
    using FrameCallback = std::function<void(const std::vector<uint8_t>&)>;
    using LogCallback = std::function<void(const std::string&)>;
    
    explicit Lsw5Simulator();
    ~Lsw5Simulator();
    
    // Control
    void start(uint16_t port = 8899);
    void stop();
    bool is_running() const;
    
    // Configuration
    void set_device_id(const std::string& device_id);
    void set_log_callback(LogCallback callback);
    
    // Frame handling
    void set_frame_callback(FrameCallback callback);
    void send_response(const std::vector<uint8_t>& request, 
                      const std::vector<uint8_t>& response);
    
    // Test scenarios
    void add_scenario(const std::string& name, 
                     const std::vector<uint8_t>& request,
                     const std::vector<uint8_t>& response);
    void load_default_scenarios();
    void run_scenario(const std::string& name);
    
    // Statistics
    uint32_t get_frames_received() const;
    uint32_t get_frames_sent() const;
    std::vector<std::string> get_scenarios() const;
    
private:
    struct Scenario {
        std::string name;
        std::vector<uint8_t> request;
        std::vector<uint8_t> response;
        bool active;
    };
    
    std::vector<Scenario> scenarios_;
    std::map<std::string, Scenario> scenario_map_;
    
    std::string device_id_;
    FrameCallback frame_callback_;
    LogCallback log_callback_;
    
    uint32_t frames_received_;
    uint32_t frames_sent_;
    
    // Private implementation
    class Impl;
    std::unique_ptr<Impl> impl_;
    
    void handle_frame(const std::vector<uint8_t>& frame);
    void send_frame(const std::vector<uint8_t>& frame);
    void log(const std::string& message);
};

} // namespace deye