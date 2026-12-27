#include "lsw5_simulator.hpp"
#include "../components/deye_core/protocol/v5.hpp"
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>

namespace deye {

Lsw5Simulator::Lsw5Simulator() 
    : device_id_("default-device")
    , frame_callback_(nullptr)
    , log_callback_(nullptr)
    , frames_received_(0)
    , frames_sent_(0)
    , running_(false)
    , impl_(nullptr) {
}

Lsw5Simulator::~Lsw5Simulator() {
    // Detach owner-owned callbacks before stop() so the final stop log cannot
    // touch a fixture that is already being destroyed.
    frame_callback_ = nullptr;
    log_callback_ = nullptr;
    stop();
}

void Lsw5Simulator::start(uint16_t port) {
    frames_received_ = 0;
    frames_sent_ = 0;
    running_ = true;
    if (log_callback_) {
        log_callback_("Lsw5Simulator started on port " + std::to_string(port));
    }
}

void Lsw5Simulator::stop() {
    running_ = false;
    if (log_callback_) {
        log_callback_("Lsw5Simulator stopped");
    }
}

bool Lsw5Simulator::is_running() const {
    return running_;
}

void Lsw5Simulator::set_device_id(const std::string& device_id) {
    device_id_ = device_id;
}

void Lsw5Simulator::set_frame_callback(FrameCallback callback) {
    frame_callback_ = callback;
}

void Lsw5Simulator::set_log_callback(LogCallback callback) {
    log_callback_ = callback;
}

void Lsw5Simulator::send_response(const std::vector<uint8_t>& request, 
                                const std::vector<uint8_t>& response) {
    // While running, the logger first receives the request frame and then
    // replies with the response frame.
    if (running_) {
        handle_frame(request);
    }
    send_frame(response);
}

void Lsw5Simulator::add_scenario(const std::string& name, 
                                const std::vector<uint8_t>& request,
                                const std::vector<uint8_t>& response) {
    validate_scenario_name(name);
    validate_frame(request);
    validate_frame(response);
    
    Scenario scenario;
    scenario.name = name;
    scenario.request = request;
    scenario.response = response;
    scenario.active = true;
    
    scenarios_.push_back(scenario);
    scenario_map_[name] = scenario;
}

void Lsw5Simulator::load_default_scenarios() {
    // Real Solarman V5 frames (1.7.5 layout): 0xA5 start, LE header, 0x15 end.
    // Request: FC03 read holding reg 0x006D count 1 (PV1 voltage).
    uint8_t mb_req[8] = {};
    const size_t mb_req_n = v5::build_modbus_read_request(1, 0x006D, 1, mb_req, sizeof(mb_req));
    std::vector<uint8_t> modbus_request(mb_req, mb_req + mb_req_n);

    const uint8_t mb_resp[] = {0x01, 0x03, 0x02, 0x09, 0x36, 0xB2, 0x4A}; // 0x0936 = 235.8V
    std::vector<uint8_t> modbus_response(mb_resp, mb_resp + sizeof(mb_resp));

    uint8_t req_frame[128] = {};
    uint8_t resp_frame[128] = {};
    const size_t req_n = v5::build_request(1, 0x12345678u,
                                           modbus_request.data(), modbus_request.size(),
                                           req_frame, sizeof(req_frame));
    const size_t resp_n = v5::build_response(1, 0x12345678u,
                                             modbus_response.data(), modbus_response.size(),
                                             resp_frame, sizeof(resp_frame));

    add_scenario("status_query",
                 std::vector<uint8_t>(req_frame, req_frame + req_n),
                 std::vector<uint8_t>(resp_frame, resp_frame + resp_n));
    add_scenario("register_read",
                 std::vector<uint8_t>(req_frame, req_frame + req_n),
                 std::vector<uint8_t>(resp_frame, resp_frame + resp_n));
}

void Lsw5Simulator::run_scenario(const std::string& name) {
    validate_scenario_name(name);
    
    auto it = scenario_map_.find(name);
    if (it != scenario_map_.end()) {
        const Scenario& scenario = it->second;
        if (scenario.active) {
            if (running_) {
                handle_frame(scenario.request);
            }
            send_frame(scenario.response);
            if (log_callback_) {
                log_callback_("Scenario '" + name + "' executed");
            }
        }
    }
}

uint32_t Lsw5Simulator::get_frames_received() const {
    return frames_received_;
}

uint32_t Lsw5Simulator::get_frames_sent() const {
    return frames_sent_;
}

std::vector<std::string> Lsw5Simulator::get_scenarios() const {
    std::vector<std::string> names;
    for (const auto& scenario : scenarios_) {
        names.push_back(scenario.name);
    }
    return names;
}

void Lsw5Simulator::get_frames_received_safe(uint32_t* output) const {
    if (output) {
        memcpy(output, &frames_received_, sizeof(frames_received_));
    }
}

void Lsw5Simulator::get_frames_sent_safe(uint32_t* output) const {
    if (output) {
        memcpy(output, &frames_sent_, sizeof(frames_sent_));
    }
}

void Lsw5Simulator::get_scenario_count_safe(uint32_t* output) const {
    if (output) {
        uint32_t count = static_cast<uint32_t>(scenarios_.size());
        memcpy(output, &count, sizeof(count));
    }
}

void Lsw5Simulator::handle_frame(const std::vector<uint8_t>& frame) {
    validate_frame(frame);
    
    if (frames_received_ < UINT32_MAX) {
        frames_received_++;
    }
    
    if (frame_callback_) {
        frame_callback_(frame);
    }
}

void Lsw5Simulator::send_frame(const std::vector<uint8_t>& frame) {
    validate_frame(frame);
    
    if (frames_sent_ < UINT32_MAX) {
        frames_sent_++;
    }
    
    if (frame_callback_) {
        frame_callback_(frame);
    }
}

void Lsw5Simulator::log(const std::string& message) {
    if (log_callback_ && !message.empty()) {
        log_callback_(message);
    }
}

void Lsw5Simulator::validate_frame(const std::vector<uint8_t>& frame) const {
    if (frame.size() > 65535) {
        fprintf(stderr, "Lsw5Simulator: Frame size too large\n");
        abort();
    }
}

void Lsw5Simulator::validate_scenario_name(const std::string& name) const {
    if (name.empty() || name.size() > 100) {
        fprintf(stderr, "Lsw5Simulator: Invalid scenario name\n");
        abort();
    }
}

} // namespace deye
