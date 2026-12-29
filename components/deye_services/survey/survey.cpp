#include "survey.hpp"

#include <cstring>
#include <algorithm>

#include "../link/solarman_v5_link.hpp"
#include "../protocol/v5.hpp"

namespace deye_services {

RegisterScanner::RegisterScanner(deye::ILink* link, deye::Store* store,
                                 const ScanConfig& config)
    : link_(link), store_(store), config_(config) {
    if (link_ == nullptr) {
        fail_scan(0, "invalid link");
        return;
    }
    progress_.total_registers =
        static_cast<uint16_t>(config_.end_addr - config_.start_addr + 1);
    progress_.total_batches =
        static_cast<uint16_t>((progress_.total_registers +
                               config_.batch_size - 1) /
                              config_.batch_size);
}

RegisterScanner::RegisterScanner(deye::ILink* link, const ScanConfig& config)
    : link_(link), store_(nullptr), config_(config) {
    if (link_ == nullptr) {
        fail_scan(0, "invalid link");
        return;
    }
    progress_.total_registers =
        static_cast<uint16_t>(config_.end_addr - config_.start_addr + 1);
    progress_.total_batches =
        static_cast<uint16_t>((progress_.total_registers +
                               config_.batch_size - 1) /
                              config_.batch_size);
}

bool RegisterScanner::start() {
    if (progress_.state != ScanProgress::State::kIdle &&
        progress_.state != ScanProgress::State::kPaused) {
        return false;
    }
    if (link_ == nullptr) {
        fail_scan(0, "invalid link");
        return false;
    }

    progress_.state = ScanProgress::State::kRunning;
    progress_.start_time_ms = 0;  // caller supplies time via process_batch
    next_addr_ = config_.start_addr;
    retry_count_ = 0;
    last_batch_time_ = 0;

    progress_.results.clear();
    progress_.processed_registers = 0;
    progress_.successful_registers = 0;
    progress_.failed_registers = 0;
    progress_.current_batch = 0;

    update_progress(0);
    return true;
}

void RegisterScanner::stop() {
    progress_.state = ScanProgress::State::kStopped;
    update_progress(0);
}

void RegisterScanner::pause() {
    if (progress_.state == ScanProgress::State::kRunning) {
        progress_.state = ScanProgress::State::kPaused;
        update_progress(0);
    }
}

void RegisterScanner::resume() {
    if (progress_.state == ScanProgress::State::kPaused) {
        progress_.state = ScanProgress::State::kRunning;
        last_batch_time_ = 0;
        update_progress(0);
    }
}

bool RegisterScanner::process_batch(uint64_t now_ms) {
    if (!can_start_batch(static_cast<uint64_t>(now_ms))) {
        return false;
    }

    return process_batch_locked(static_cast<uint64_t>(now_ms));
}

void RegisterScanner::update_config(const ScanConfig& config) {
    config_ = config;
    progress_.total_registers =
        static_cast<uint16_t>(config_.end_addr - config_.start_addr + 1);
    progress_.total_batches =
        static_cast<uint16_t>((progress_.total_registers +
                               config_.batch_size - 1) /
                              config_.batch_size);
}

bool RegisterScanner::can_start_batch(uint64_t now_ms) const {
    if (progress_.state != ScanProgress::State::kRunning) return false;
    if (next_addr_ > config_.end_addr) return false;

    // Check batch interval
    if (now_ms - last_batch_time_ < config_.batch_interval_ms) return false;

    // Check retry timeout
    if (retry_count_ > 0 &&
        now_ms - last_batch_time_ < config_.timeout_ms) {
        return false;
    }

    return true;
}

bool RegisterScanner::process_batch_locked(uint64_t now_ms) {
    auto batch = get_next_batch();
    if (batch.empty()) return false;

    // Build Modbus FC03 read-holding request for the first address in batch.
    // Each register is 2 bytes; batch_size registers = batch_size * 2 bytes.
    uint8_t modbus_req[256];
    size_t modbus_len = deye::v5::build_modbus_read_request(
        1,  // slave id
        batch[0],
        static_cast<uint16_t>(batch.size()),
        modbus_req, sizeof(modbus_req));

    if (modbus_len == 0) {
        fail_scan(now_ms, "modbus request build failed");
        return false;
    }

    // Wrap in Solarman V5 request frame
    uint8_t v5_frame[512];
    size_t v5_len = deye::v5::build_request(
        0,  // seq (managed by link in full implementation)
        0,  // logger SN (0 = learning mode)
        modbus_req, modbus_len,
        v5_frame, sizeof(v5_frame));

    if (v5_len == 0) {
        fail_scan(now_ms, "v5 frame build failed");
        return false;
    }

    // Send via ILink
    if (!link_->send_frame(v5_frame, v5_len)) {
        retry_count_++;
        if (retry_count_ >= config_.max_retries) {
            fail_scan(now_ms, "max retries exceeded");
            return false;
        }
        return false;
    }

    // Mark batch as in-flight
    last_batch_time_ = static_cast<uint32_t>(now_ms);
    retry_count_ = 0;

    progress_.current_batch++;
    update_progress(now_ms);

    // Check if scan is complete (all batches sent)
    if (next_addr_ > config_.end_addr) {
        complete_scan(now_ms);
    }

    return true;
}

void RegisterScanner::handle_batch_result(
    const std::vector<uint32_t>& values, bool success,
    const std::string& error) {
    size_t batch_start_addr =
        static_cast<size_t>(config_.start_addr) +
        static_cast<size_t>(progress_.processed_registers);

    size_t batch_size =
        std::min(values.size(),
                 static_cast<size_t>(config_.batch_size));

    for (size_t i = 0; i < batch_size; ++i) {
        uint16_t addr = static_cast<uint16_t>(batch_start_addr + i);
        uint32_t value = i < values.size() ? values[i] : 0;

        RegisterScanResult result;
        result.address = addr;
        result.value = value;
        result.success = success;
        result.error = error;

        progress_.results.push_back(result);

        if (success) {
            progress_.successful_registers++;
            if (store_ != nullptr) {
                store_->set_register_value(addr, value, deye::Quality::Good,
                                           "scan");
            }
        } else {
            progress_.failed_registers++;
        }

        progress_.processed_registers++;

        if (result_callback_) {
            result_callback_(result);
        }
    }

    if (progress_callback_) {
        progress_callback_(progress_);
    }
}

void RegisterScanner::update_progress(uint64_t now_ms) {
    progress_.last_update_ms = static_cast<uint32_t>(now_ms);

    if (progress_callback_) {
        progress_callback_(progress_);
    }
}

void RegisterScanner::complete_scan(uint64_t now_ms) {
    progress_.state = ScanProgress::State::kCompleted;
    update_progress(now_ms);
}

void RegisterScanner::fail_scan(uint64_t now_ms,
                                const std::string& error) {
    progress_.state = ScanProgress::State::kFailed;
    progress_.error = error;
    update_progress(now_ms);
}

std::vector<uint16_t> RegisterScanner::get_next_batch() {
    std::vector<uint16_t> batch;

    for (size_t i = 0; i < config_.batch_size &&
                        next_addr_ <= config_.end_addr; ++i) {
        batch.push_back(next_addr_++);
    }

    return batch;
}

void RegisterScanner::mark_batch_completed() {
    // Reserved for future use
}

} // namespace deye_services
