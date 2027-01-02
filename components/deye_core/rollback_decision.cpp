#include "rollback_decision.hpp"

namespace deye_core {

RollbackAction decide_rollback(const RollbackState& s) {
    // Emergency reboot counting (panic/watchdog) — independent of pending_verify.
    if (s.emergency_reboot) {
        if (s.fail_count + 1 >= s.max_fail_count) {
            return RollbackAction::Emergency;
        }
        return RollbackAction::IncrementCounter;
    }

    // Only act on rollback logic when image is pending verification.
    if (!s.pending_verify) {
        // Already confirmed — reset counter after stable operation.
        if (s.elapsed_ms >= s.stable_threshold_ms && s.fail_count > 0) {
            return RollbackAction::ResetCounter;
        }
        return RollbackAction::None;
    }

    // Pending verify: check web server.
    if (!s.web_ok) {
        return RollbackAction::None; // wait, web not up yet
    }

    // Wi-Fi configured but no IP yet.
    if (s.has_credentials && !s.wifi_ok) {
        if (s.timed_out) {
            return RollbackAction::Invalidate; // 5 min timeout -> rollback
        }
        return RollbackAction::None; // still waiting
    }

    // Web OK and (no credentials or IP received) -> confirm.
    // But only reset counter after 10 min stable.
    if (s.elapsed_ms >= s.stable_threshold_ms && s.fail_count > 0) {
        return RollbackAction::ResetCounter; // will be handled before confirm
    }
    return RollbackAction::Confirm;
}

} // namespace deye_core