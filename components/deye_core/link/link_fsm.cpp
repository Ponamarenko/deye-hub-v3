#include "link_fsm.hpp"

namespace deye {

LinkFsm::LinkFsm(RetryPolicy* retry_policy)
    : current_state_(LinkState::Disconnected)
    , retry_policy_(retry_policy)
    , state_callback_(nullptr)
    , state_user_data_(nullptr)
    , event_callback_(nullptr)
    , event_user_data_(nullptr) {
    context_.last_activity_ms = 0;
    context_.retry_count = 0;
    context_.bytes_sent = 0;
    context_.bytes_received = 0;
}

void LinkFsm::set_state_callback(StateCallback callback, void* user_data) {
    state_callback_ = callback;
    state_user_data_ = user_data;
}

void LinkFsm::set_event_callback(EventCallback callback, void* user_data) {
    event_callback_ = callback;
    event_user_data_ = user_data;
}

void LinkFsm::handle_event(LinkEvent event, const LinkContext& context) {
    if (event_callback_) {
        event_callback_(event, context, event_user_data_);
    }

    switch (event) {
        case LinkEvent::Connect:
            handle_connect_event(context);
            break;
        case LinkEvent::Disconnect:
            handle_disconnect_event(context);
            break;
        case LinkEvent::ConnectionSuccess:
            handle_connection_success_event(context);
            break;
        case LinkEvent::ConnectionFailure:
            handle_connection_failure_event(context);
            break;
        case LinkEvent::DataReceived:
            handle_data_received_event(context);
            break;
        case LinkEvent::DataSent:
            handle_data_sent_event(context);
            break;
    }
}

LinkState LinkFsm::get_current_state() const {
    return current_state_;
}

bool LinkFsm::is_connected() const {
    return current_state_ == LinkState::Connected;
}

bool LinkFsm::is_connecting() const {
    return current_state_ == LinkState::Connecting;
}

bool LinkFsm::is_disconnected() const {
    return current_state_ == LinkState::Disconnected;
}

bool LinkFsm::is_error() const {
    return current_state_ == LinkState::Error;
}

const LinkContext& LinkFsm::get_context() const {
    return context_;
}

void LinkFsm::transition_to(LinkState new_state) {
    LinkState old_state = current_state_;
    current_state_ = new_state;

    if (state_callback_) {
        state_callback_(old_state, new_state, state_user_data_);
    }
}

void LinkFsm::handle_connect_event(const LinkContext& context) {
    if (current_state_ == LinkState::Disconnected || current_state_ == LinkState::Error) {
        transition_to(LinkState::Connecting);
        context_ = context;
    }
}

void LinkFsm::handle_disconnect_event(const LinkContext& context) {
    if (current_state_ == LinkState::Connected || current_state_ == LinkState::Connecting) {
        transition_to(LinkState::Disconnected);
        context_ = context;
    }
}

void LinkFsm::handle_connection_success_event(const LinkContext& context) {
    if (current_state_ == LinkState::Connecting) {
        transition_to(LinkState::Connected);
        context_ = context;
    }
}

void LinkFsm::handle_connection_failure_event(const LinkContext& context) {
    if (current_state_ == LinkState::Connecting) {
        transition_to(LinkState::Error);
        context_ = context;
        context_.error_message = "Connection failed";
    }
}

void LinkFsm::handle_data_received_event(const LinkContext& context) {
    if (current_state_ == LinkState::Connected) {
        context_ = context;
    }
}

void LinkFsm::handle_data_sent_event(const LinkContext& context) {
    if (current_state_ == LinkState::Connected) {
        context_ = context;
    }
}

} // namespace deye
