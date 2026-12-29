#pragma once

#include "../store/store.hpp"
#include "../link/solarman_v5_link.hpp"
#include <cstdint>
#include <cstddef>
#include <vector>
#include <string>
#include <functional>

namespace deye_services {

// Result of reading a single register during a scan.
struct RegisterScanResult {
    uint16_t address = 0;
    uint32_t value = 0;          // raw uint32 (u16 stored in low 16 bits)
    bool success = false;
    std::string error;
};

// Configuration for a register scan session.
struct ScanConfig {
    uint16_t start_addr = 0x0000;
    uint16_t end_addr = 0x00FF;
    uint16_t batch_size = 10;    // registers per request
    uint32_t batch_interval_ms = 1000;  // ms between batches
    uint8_t max_retries = 3;
    uint32_t timeout_ms = 5000;
};

// Progress tracking for a scan session.
struct ScanProgress {
    enum class State : uint8_t {
        kIdle,
        kRunning,
        kPaused,
        kCompleted,
        kFailed,
        kStopped,
    };

    State state = State::kIdle;
    uint16_t total_registers = 0;
    uint16_t processed_registers = 0;
    uint16_t successful_registers = 0;
    uint16_t failed_registers = 0;
    uint16_t current_batch = 0;
    uint16_t total_batches = 0;
    uint32_t start_time_ms = 0;
    uint32_t last_update_ms = 0;
    std::string error;
    std::vector<RegisterScanResult> results;

    double progress() const {
        if (total_registers == 0) return 0.0;
        return static_cast<double>(processed_registers) / total_registers;
    }

    bool is_complete() const {
        return state == State::kCompleted || state == State::kFailed;
    }
};

// RegisterScanner — synchronous register scan service built on top of ILink.
// Scan is triggered only by an explicit call (AGENTS.md §4.7): no automatic
// background polling. All time values are passed in by the caller (timer-free).
class RegisterScanner {
public:
    using ProgressCallback = std::function<void(const ScanProgress&)>;
    using ResultCallback = std::function<void(const RegisterScanResult&)>;

    RegisterScanner(deye::ILink* link, deye::Store* store,
                    const ScanConfig& config);
    RegisterScanner(deye::ILink* link, const ScanConfig& config);

    // Control interface
    bool start();
    void stop();
    void pause();
    void resume();

    // Progress and results
    const ScanProgress& get_progress() const { return progress_; }
    const std::vector<RegisterScanResult>& get_results() const {
        return progress_.results;
    }

    // Process one batch synchronously (called by platform loop).
    // Returns true if a batch was processed, false if idle/paused/complete.
    bool process_batch(uint64_t now_ms);

    // Configuration
    void update_config(const ScanConfig& config);
    const ScanConfig& get_config() const { return config_; }

    // Callbacks
    void set_progress_callback(ProgressCallback callback) {
        progress_callback_ = std::move(callback);
    }
    void set_result_callback(ResultCallback callback) {
        result_callback_ = std::move(callback);
    }

private:
    deye::ILink* link_;
    deye::Store* store_;
    ScanConfig config_;
    ScanProgress progress_;

    ProgressCallback progress_callback_;
    ResultCallback result_callback_;

    uint16_t next_addr_ = 0;
    uint8_t retry_count_ = 0;
    uint32_t last_batch_time_ = 0;

    bool can_start_batch(uint64_t now_ms) const;
    bool process_batch_locked(uint64_t now_ms);
    void handle_batch_result(const std::vector<uint32_t>& values,
                             bool success, const std::string& error);
    void update_progress(uint64_t now_ms);
    void complete_scan(uint64_t now_ms);
    void fail_scan(uint64_t now_ms, const std::string& error);

    std::vector<uint16_t> get_next_batch();
    void mark_batch_completed();
};

} // namespace deye_services
