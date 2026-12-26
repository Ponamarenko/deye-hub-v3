#include "link_fsm.hpp"
#include <iostream>

namespace deye {

LinkFsm::LinkFsm(std::shared_ptr<RetryPolicy> retry_policy)
    : current_state_(LinkState::Disconnected)
    , retry_policy_(retry_policy)
    , context_{} {
}

void LinkFsm::set_state_callback(StateCallback callback) {
    state_callback_ = callback;
}

void LinkFsm::set_event_callback(EventCallback callback) {
    event_callback_ = callback;
}

void LinkFsm::handle_event(LinkEvent event, const LinkContext& context) {
    if (event_callback_) {
        event_callback_(event, context);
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
        state_callback_(old_state, new_state);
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