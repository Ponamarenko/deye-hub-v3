#pragma once

#include <cstdint>
#include <string>
#include <functional>

namespace deye {

class RetryPolicy;

enum class LinkState {
    Disconnected,
    Connecting,
    Connected,
    Error
};

enum class LinkEvent {
    Connect,
    Disconnect,
    ConnectionSuccess,
    ConnectionFailure,
    DataReceived,
    DataSent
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
    bool is_disconnected() const;
    bool is_error() const;

    const LinkContext& get_context() const;

private:
    LinkState current_state_;
    LinkContext context_;
    RetryPolicy* retry_policy_;
    StateCallback state_callback_;
    void* state_user_data_;
    EventCallback event_callback_;
    void* event_user_data_;

    void transition_to(LinkState new_state);
    void handle_connect_event(const LinkContext& context);
    void handle_disconnect_event(const LinkContext& context);
    void handle_connection_success_event(const LinkContext& context);
    void handle_connection_failure_event(const LinkContext& context);
    void handle_data_received_event(const LinkContext& context);
    void handle_data_sent_event(const LinkContext& context);
};

} // namespace deye
