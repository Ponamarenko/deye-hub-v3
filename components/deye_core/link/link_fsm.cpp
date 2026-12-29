#include "link_fsm.hpp"
#include "retry_policy.hpp"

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

    LinkState from = current_state_;
    LinkState to = from;

    switch (current_state_) {
        case LinkState::Disconnected:
            if (event == LinkEvent::Connect) {
                to = LinkState::Connecting;
            }
            break;

        case LinkState::Connecting:
            if (event == LinkEvent::ConnectionSuccess) {
                to = LinkState::Quiet;
            } else if (event == LinkEvent::ConnectionFailure) {
                to = LinkState::Cooldown;
            } else if (event == LinkEvent::Disconnect ||
                       event == LinkEvent::CloseRequested) {
                to = LinkState::Disconnected;
            }
            break;

        case LinkState::Quiet:
            if (event == LinkEvent::QuietDone) {
                to = LinkState::Connected;
            } else if (event == LinkEvent::Disconnect ||
                       event == LinkEvent::CloseRequested) {
                to = LinkState::Disconnected;
            }
            break;

        case LinkState::Connected:
            if (event == LinkEvent::RequestOk) {
                to = LinkState::Connected;
                context_ = context;
            } else if (event == LinkEvent::RequestStale ||
                       event == LinkEvent::RequestTimeout ||
                       event == LinkEvent::RequestCrcError) {
                to = LinkState::Degraded;
            } else if (event == LinkEvent::Disconnect ||
                       event == LinkEvent::CloseRequested) {
                to = LinkState::Disconnected;
            } else if (event == LinkEvent::DataReceived ||
                       event == LinkEvent::DataSent) {
                context_ = context;
            }
            break;

        case LinkState::Degraded:
            if (event == LinkEvent::RequestOk) {
                to = LinkState::Connected;
            } else if (event == LinkEvent::Disconnect ||
                       event == LinkEvent::CloseRequested) {
                to = LinkState::Disconnected;
            } else if (event == LinkEvent::RequestTimeout ||
                       event == LinkEvent::RequestCrcError) {
                to = LinkState::Cooldown;
            }
            break;

        case LinkState::Cooldown:
            if (event == LinkEvent::CloseRequested) {
                to = LinkState::Disconnected;
            }
            // Cooldown → Reconnect is driven by tick(now_ms)
            break;

        case LinkState::Reconnect:
            if (event == LinkEvent::CloseRequested) {
                to = LinkState::Disconnected;
            }
            break;

        case LinkState::Error:
            if (event == LinkEvent::Disconnect ||
                event == LinkEvent::CloseRequested) {
                to = LinkState::Disconnected;
            }
            break;
    }

    if (to != from) {
        transition_to(to);
    }

    // Update context for informational events
    if (event == LinkEvent::DataReceived || event == LinkEvent::DataSent ||
        event == LinkEvent::RequestOk) {
        context_ = context;
    }
}

void LinkFsm::tick(uint64_t now_ms) {
    // Drive Cooldown -> Reconnect after the retry cooldown period
    if (current_state_ == LinkState::Cooldown && retry_policy_ != nullptr) {
        if (!retry_policy_->cooldown_active(now_ms)) {
            transition_to(LinkState::Reconnect);
        }
    }

    // Drive Reconnect -> Connecting (attempt a new connection)
    if (current_state_ == LinkState::Reconnect) {
        transition_to(LinkState::Connecting);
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

bool LinkFsm::is_quiet() const {
    return current_state_ == LinkState::Quiet;
}

bool LinkFsm::is_disconnected() const {
    return current_state_ == LinkState::Disconnected;
}

bool LinkFsm::is_degraded() const {
    return current_state_ == LinkState::Degraded;
}

bool LinkFsm::is_cooldown() const {
    return current_state_ == LinkState::Cooldown;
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

} // namespace deye
