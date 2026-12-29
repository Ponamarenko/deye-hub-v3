#pragma once

#include <cstdint>
#include <string>
#include <functional>

namespace deye {

class RetryPolicy;

enum class LinkState {
    Disconnected,
    Connecting,
    Quiet,
    Connected,
    Degraded,
    Cooldown,
    Reconnect,
    Error
};

enum class LinkEvent {
    Connect,
    Disconnect,
    ConnectionSuccess,
    ConnectionFailure,
    DataReceived,
    DataSent,
    RequestSent,
    RequestOk,
    RequestStale,
    RequestTimeout,
    RequestCrcError,
    QuietDone,
    CloseRequested
};

struct LinkContext {
    uint64_t last_activity_ms;
    uint32_t retry_count;
    std::string error_message;
    uint32_t bytes_sent;
    uint32_t bytes_received;
};

class LinkFsm {
public:
    using StateCallback = void (*)(LinkState, LinkState, void* user_data);
    using EventCallback = void (*)(LinkEvent, const LinkContext&, void* user_data);

    explicit LinkFsm(RetryPolicy* retry_policy = nullptr);

    void set_state_callback(StateCallback callback, void* user_data = nullptr);
    void set_event_callback(EventCallback callback, void* user_data = nullptr);

    void handle_event(LinkEvent event, const LinkContext& context = {});
    LinkState get_current_state() const;

    bool is_connected() const;
    bool is_connecting() const;
    bool is_quiet() const;
    bool is_disconnected() const;
    bool is_degraded() const;
    bool is_cooldown() const;
    bool is_error() const;

    const LinkContext& get_context() const;

    // Advance time-driven state transitions (Cooldown -> Reconnect -> Connecting).
    // Called from the HAL tick loop with monotonic ms.
    void tick(uint64_t now_ms);

private:
    LinkState current_state_;
    LinkContext context_;
    RetryPolicy* retry_policy_;
    StateCallback state_callback_;
    void* state_user_data_;
    EventCallback event_callback_;
    void* event_user_data_;

    void transition_to(LinkState new_state);
};

} // namespace deye
