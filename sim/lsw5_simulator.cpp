#include "lsw5_simulator.hpp"
#include "../components/deye_core/protocol/v5.hpp"
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <vector>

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

// Build a V5 frame with given modbus payload and parameters
static std::vector<uint8_t> build_v5_frame(uint16_t seq, uint32_t logger_sn,
                                           const uint8_t* modbus, size_t modbus_len,
                                           bool is_response) {
    uint8_t frame[256] = {};
    size_t n = is_response
        ? v5::build_response(seq, logger_sn, modbus, modbus_len, frame, sizeof(frame))
        : v5::build_request(seq, logger_sn, modbus, modbus_len, frame, sizeof(frame));
    return std::vector<uint8_t>(frame, frame + n);
}

// Build FC03 read request for given address and count
static std::vector<uint8_t> build_modbus_read(uint8_t slave_id, uint16_t addr, uint16_t count) {
    uint8_t mb[8] = {};
    size_t n = v5::build_modbus_read_request(slave_id, addr, count, mb, sizeof(mb));
    return std::vector<uint8_t>(mb, mb + n);
}

// Build FC03 response with given register values (u16, big-endian per register)
static std::vector<uint8_t> build_modbus_response(const std::vector<uint16_t>& values) {
    std::vector<uint8_t> mb;
    mb.push_back(0x01);  // slave id
    mb.push_back(0x03);  // FC03
    mb.push_back(static_cast<uint8_t>(values.size() * 2));  // byte count
    for (uint16_t v : values) {
        mb.push_back(static_cast<uint8_t>(v >> 8));
        mb.push_back(static_cast<uint8_t>(v & 0xFF));
    }
    // CRC16
    uint16_t crc = v5::modbus_crc16(mb.data(), mb.size());
    mb.push_back(static_cast<uint8_t>(crc & 0xFF));
    mb.push_back(static_cast<uint8_t>(crc >> 8));
    return mb;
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

    // ---- Extended scenarios for simulator metrics (AGENTS.md M2) ----
    // All scenarios use logger SN 0x12345678, seq increments per scenario.

    // 1. fast: multiple rapid requests with valid responses
    {
        auto req = build_v5_frame(10, 0x12345678u, build_modbus_read(1, 0x006D, 1).data(), 8, false);
        auto resp = build_v5_frame(10, 0x12345678u, build_modbus_response({0x0936}).data(), 7, true);
        add_scenario("fast_1", req, resp);
    }
    {
        auto req = build_v5_frame(11, 0x12345678u, build_modbus_read(1, 0x006E, 1).data(), 8, false);
        auto resp = build_v5_frame(11, 0x12345678u, build_modbus_response({0x0078}).data(), 7, true);
        add_scenario("fast_2", req, resp);
    }
    {
        auto req = build_v5_frame(12, 0x12345678u, build_modbus_read(1, 0x0096, 1).data(), 8, false);
        auto resp = build_v5_frame(12, 0x12345678u, build_modbus_response({0x0928}).data(), 7, true);
        add_scenario("fast_3", req, resp);
    }

    // 2. slow: single request with long delay (simulated by test), valid response
    {
        auto req = build_v5_frame(20, 0x12345678u, build_modbus_read(1, 0x00B7, 1).data(), 8, false);
        auto resp = build_v5_frame(20, 0x12345678u, build_modbus_response({0x1F90}).data(), 7, true); // 52.0V
        add_scenario("slow", req, resp);
    }

    // 3. stale: response with wrong seq (seq mismatch)
    {
        auto req = build_v5_frame(30, 0x12345678u, build_modbus_read(1, 0x00B8, 1).data(), 8, false);
        // Response has seq 31 instead of 30 -> stale
        auto resp = build_v5_frame(31, 0x12345678u, build_modbus_response({0x0064}).data(), 7, true); // 100%
        add_scenario("stale_seq", req, resp);
    }

    // 4. backlog: multiple requests queued before response
    {
        auto req = build_v5_frame(40, 0x12345678u, build_modbus_read(1, 0x00BE, 1).data(), 8, false);
        auto resp = build_v5_frame(40, 0x12345678u, build_modbus_response({0x0E10}).data(), 7, true); // 3600W
        add_scenario("backlog_1", req, resp);
    }
    {
        auto req = build_v5_frame(41, 0x12345678u, build_modbus_read(1, 0x00AF, 1).data(), 8, false);
        auto resp = build_v5_frame(41, 0x12345678u, build_modbus_response({0x0E10}).data(), 7, true);
        add_scenario("backlog_2", req, resp);
    }

    // 5. silent: request sent, no response (simulator doesn't send response)
    {
        auto req = build_v5_frame(50, 0x12345678u, build_modbus_read(1, 0x0060, 2).data(), 8, false);
        // No response - will be handled as timeout by link layer
        add_scenario("silent", req, {});
    }

    // 6. truncated: response frame cut short (missing checksum/end)
    {
        auto req = build_v5_frame(60, 0x12345678u, build_modbus_read(1, 0x004F, 1).data(), 8, false);
        auto full_resp = build_v5_frame(60, 0x12345678u, build_modbus_response({0x1388}).data(), 7, true); // 50.00 Hz
        // Truncate last 3 bytes (checksum + end + padding)
        std::vector<uint8_t> truncated(full_resp.begin(), full_resp.end() - 3);
        add_scenario("truncated", req, truncated);
    }

    // 7. no_seq_echo: response with different seq (not echoing request seq)
    {
        auto req = build_v5_frame(70, 0x12345678u, build_modbus_read(1, 0x003B, 1).data(), 8, false);
        auto resp = build_v5_frame(99, 0x12345678u, build_modbus_response({0x0002}).data(), 7, true); // status=normal
        add_scenario("no_seq_echo", req, resp);
    }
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

void Lsw5Simulator::generate_metrics_table(const std::string& output_path) const {
    std::ofstream out(output_path);
    if (!out) {
        fprintf(stderr, "Lsw5Simulator: Cannot open %s for writing\n", output_path.c_str());
        return;
    }

    out << "# Simulator Metrics (AGENTS.md M2)\n\n";
    out << "Generated from `Lsw5Simulator::load_default_scenarios()`.\n\n";
    out << "| Scenario | Request Len | Response Len | Seq Match | Notes |\n";
    out << "|----------|-------------|--------------|-----------|-------|\n";

    for (const auto& scenario : scenarios_) {
        bool seq_match = true;
        if (!scenario.response.empty() && scenario.request.size() >= 4 && scenario.response.size() >= 4) {
            // Seq is at bytes 3-4 (0-indexed: 3,4) in V5 frame
            uint8_t req_seq_lo = scenario.request[3];
            uint8_t resp_seq_lo = scenario.response[3];
            seq_match = (req_seq_lo == resp_seq_lo);
        }
        std::string notes;
        if (scenario.name.find("stale") != std::string::npos) notes = "stale seq";
        else if (scenario.name.find("silent") != std::string::npos) notes = "no response";
        else if (scenario.name.find("truncated") != std::string::npos) notes = "truncated frame";
        else if (scenario.name.find("no_seq_echo") != std::string::npos) notes = "seq not echoed";
        else if (scenario.name.find("backlog") != std::string::npos) notes = "queued request";
        else if (scenario.name.find("fast") != std::string::npos) notes = "rapid";
        else if (scenario.name.find("slow") != std::string::npos) notes = "delayed";

        out << "| " << scenario.name << " | " << scenario.request.size()
            << " | " << scenario.response.size() << " | "
            << (seq_match ? "yes" : "no") << " | " << notes << " |\n";
    }
    out << "\n";
    out << "Total scenarios: " << scenarios_.size() << "\n";
}

} // namespace deye