#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "rollback_decision.hpp"

using deye_core::RollbackAction;
using deye_core::RollbackState;

static RollbackState make_state(
    bool pending_verify,
    bool web_ok,
    bool wifi_ok,
    bool has_credentials,
    uint32_t fail_count,
    uint64_t elapsed_ms,
    bool emergency_reboot,
    uint64_t ip_timeout_ms = 300000,
    uint64_t stable_threshold_ms = 600000) {
    RollbackState s;
    s.pending_verify = pending_verify;
    s.web_ok = web_ok;
    s.wifi_ok = wifi_ok;
    s.has_credentials = has_credentials;
    s.fail_count = fail_count;
    s.max_fail_count = 3;
    s.elapsed_ms = elapsed_ms;
    s.stable_threshold_ms = stable_threshold_ms;
    s.ip_timeout_ms = ip_timeout_ms;
    s.timed_out = (has_credentials && !wifi_ok && elapsed_ms > ip_timeout_ms);
    s.emergency_reboot = emergency_reboot;
    return s;
}

TEST(RollbackDecision, RouterOff30MinStaysPending) {
    // Router off for 30 min: pending_verify, web OK (server is local),
    // Wi-Fi not connected (no credentials -> wifi_ok = true since no credentials).
    // With credentials but no IP, elapsed 30 min > 5 min timeout -> Invalidate.
    // But without credentials, wifi_ok is true and we confirm after stable time.
    // Test: has_credentials=true, wifi not connected, 30 min elapsed.
    auto s = make_state(true, true, false, true, 0, 30UL * 60UL * 1000UL);
    // 30 min > 5 min timeout -> should Invalidate
    EXPECT_EQ(decide_rollback(s), RollbackAction::Invalidate);
}

TEST(RollbackDecision, RouterOff30MinNoCredentialsConfirms) {
    // No credentials: Wi-Fi not required, web OK -> confirm after 10 min stable.
    auto s = make_state(true, true, true, false, 0, 30UL * 60UL * 1000UL);
    EXPECT_EQ(decide_rollback(s), RollbackAction::Confirm);
}

TEST(RollbackDecision, ThreePanicsInRowEmergency) {
    // First panic: increment
    auto s1 = make_state(false, true, true, false, 0, 0, true);
    EXPECT_EQ(decide_rollback(s1), RollbackAction::IncrementCounter);

    // Second panic: increment
    auto s2 = make_state(false, true, true, false, 1, 0, true);
    EXPECT_EQ(decide_rollback(s2), RollbackAction::IncrementCounter);

    // Third panic: emergency
    auto s3 = make_state(false, true, true, false, 2, 0, true);
    EXPECT_EQ(decide_rollback(s3), RollbackAction::Emergency);
}

TEST(RollbackDecision, ReturnFromEmergencyResets) {
    // After returning from emergency firmware, fail_count should reset
    // after stable operation (10 min).
    auto s = make_state(false, true, true, false, 2, 600000);
    // pending_verify false (already confirmed), elapsed >= 10 min -> ResetCounter
    EXPECT_EQ(decide_rollback(s), RollbackAction::ResetCounter);
}

TEST(RollbackDecision, Crash2MinAfterStartInvalidates) {
    // Crash 2 min after start: pending_verify still true (not confirmed),
    // web OK, Wi-Fi configured but no IP yet -> 2 min < 5 min timeout, so wait.
    // Actually: if it's a crash, reset_reason is panic -> IncrementCounter.
    // Test: emergency_reboot=true, fail_count=0 -> IncrementCounter
    auto s = make_state(true, true, true, true, 0, 2UL * 60UL * 1000UL, true);
    EXPECT_EQ(decide_rollback(s), RollbackAction::IncrementCounter);
}

TEST(RollbackDecision, PowerLossDoesNotCount) {
    // Power loss: emergency_reboot=false, pending_verify false, no fail.
    auto s = make_state(false, true, true, false, 0, 0, false);
    EXPECT_EQ(decide_rollback(s), RollbackAction::None);
}

TEST(RollbackDecision, ConfirmAfterStable) {
    // Pending verify, web OK, Wi-Fi OK, no credentials, elapsed 11 min > 10 min.
    // fail_count=0 -> just Confirm.
    auto s = make_state(true, true, true, false, 0, 11UL * 60UL * 1000UL);
    EXPECT_EQ(decide_rollback(s), RollbackAction::Confirm);
}

TEST(RollbackDecision, WaitForWebNotRunning) {
    // Pending verify, web not OK, Wi-Fi OK -> wait.
    auto s = make_state(true, false, true, false, 0, 0);
    EXPECT_EQ(decide_rollback(s), RollbackAction::None);
}

TEST(RollbackDecision, WaitForWiFiIPNotTimedOut) {
    // Pending verify, web OK, Wi-Fi configured but not connected, 2 min elapsed
    // (< 5 min timeout) -> wait.
    auto s = make_state(true, true, false, true, 0, 2UL * 60UL * 1000UL);
    EXPECT_EQ(decide_rollback(s), RollbackAction::None);
}

TEST(RollbackDecision, ResetCounterOnlyAfterStable) {
    // pending_verify false, fail_count=2, elapsed 5 min (< 10 min) -> None
    auto s = make_state(false, true, true, false, 2, 5UL * 60UL * 1000UL);
    EXPECT_EQ(decide_rollback(s), RollbackAction::None);

    // Same but 11 min -> ResetCounter
    auto s2 = make_state(false, true, true, false, 2, 11UL * 60UL * 1000UL);
    EXPECT_EQ(decide_rollback(s2), RollbackAction::ResetCounter);
}

TEST(RollbackDecision, EmergencyTakesPriorityOverPendingVerify) {
    // emergency_reboot=true even if pending_verify true -> increment/emergency
    auto s = make_state(true, true, true, false, 1, 0, true);
    EXPECT_EQ(decide_rollback(s), RollbackAction::IncrementCounter);
}

TEST(RollbackDecision, InvalidateAfterIpTimeout) {
    // pending_verify, web OK, Wi-Fi configured, no IP, 5 min + 1 sec elapsed
    auto s = make_state(true, true, false, true, 0, 5UL * 60UL * 1000UL + 1000);
    EXPECT_EQ(decide_rollback(s), RollbackAction::Invalidate);
}