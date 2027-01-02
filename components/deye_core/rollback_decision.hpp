#ifndef DEYE_ROLLBACK_DECISION_HPP
#define DEYE_ROLLBACK_DECISION_HPP

#include <cstdint>

namespace deye_core {

enum class RollbackAction {
    None,
    Confirm,          // mark app valid, image is good
    Invalidate,       // mark app invalid + reboot (rollback)
    Emergency,        // switch boot partition to factory + restart
    IncrementCounter, // increment sc_fail counter (emergency reboot)
    ResetCounter,     // reset sc_fail counter after stable operation
};

struct RollbackState {
    bool pending_verify;        // esp_ota_get_state_partition() == ESP_OTA_IMG_PENDING_VERIFY
    bool web_ok;               // web server responds (is_running)
    bool wifi_ok;              // STA connected (or no credentials needed)
    bool has_credentials;      // Wi-Fi credentials configured
    uint32_t fail_count;       // current sc_fail counter
    uint32_t max_fail_count;   // threshold (3)
    uint64_t elapsed_ms;       // time since boot
    uint64_t stable_threshold_ms; // 10 min = 600000
    uint64_t ip_timeout_ms;    // 5 min = 300000
    bool timed_out;            // elapsed > ip_timeout while waiting for IP
    bool emergency_reboot;      // panic/watchdog reset reason
};

// Pure decision function for OTA rollback / emergency switch.
// Returns the action the caller should perform this tick.
RollbackAction decide_rollback(const RollbackState& s);

} // namespace deye_core

#endif // DEYE_ROLLBACK_DECISION_HPP