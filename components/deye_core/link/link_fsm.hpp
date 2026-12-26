#pragma once

#include <memory>
#include <variant>
#include <chrono>
#include <string>
#include <functional>

namespace deye {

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
    std::chrono::steady_clock::time_point last_activity;
    uint32_t retry_count;
    std::string error_message;
    uint32_t bytes_sent;
    uint32_t bytes_received;
};

class LinkFsm {
public:
    using StateCallback = std::function<void(LinkState, LinkState)>;
    using EventCallback = std::function<void(LinkEvent, const LinkContext&)>;
    
    explicit LinkFsm(std::shared_ptr<class RetryPolicy> retry_policy);
    
    void set_state_callback(StateCallback callback);
    void set_event_callback(EventCallback callback);
    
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
    std::shared_ptr<class RetryPolicy> retry_policy_;
    StateCallback state_callback_;
    EventCallback event_callback_;
    
    void transition_to(LinkState new_state);
    void handle_connect_event(const LinkContext& context);
    void handle_disconnect_event(const LinkContext& context);
    void handle_connection_success_event(const LinkContext& context);
    void handle_connection_failure_event(const LinkContext& context);
    void handle_data_received_event(const LinkContext& context);
    void handle_data_sent_event(const LinkContext& context);
};

} // namespace deye