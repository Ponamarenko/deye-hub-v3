#include <gtest/gtest.h>
#include <memory>
#include <chrono>
#include "../../components/deye_core/link/link_fsm.hpp"
#include "../../components/deye_core/link/retry_policy.hpp"

using namespace deye;

class LinkFsmTest : public ::testing::Test {
protected:
    void SetUp() override {
        retry_policy_ = std::make_shared<RetryPolicy>();
        fsm_ = std::make_shared<LinkFsm>(retry_policy_);
    }
    
    void TearDown() override {
        fsm_.reset();
        retry_policy_.reset();
    }
    
    std::shared_ptr<RetryPolicy> retry_policy_;
    std::shared_ptr<LinkFsm> fsm_;
};

TEST_F(LinkFsmTest, InitialStateIsDisconnected) {
    EXPECT_EQ(fsm_->get_current_state(), LinkState::Disconnected);
    EXPECT_TRUE(fsm_->is_disconnected());
    EXPECT_FALSE(fsm_->is_connected());
    EXPECT_FALSE(fsm_->is_connecting());
    EXPECT_FALSE(fsm_->is_error());
}

TEST_F(LinkFsmTest, ConnectEventFromDisconnected) {
    bool state_changed = false;
    LinkState from_state, to_state;
    
    fsm_->set_state_callback([&](LinkState from, LinkState to) {
        state_changed = true;
        from_state = from;
        to_state = to;
    });
    
    LinkContext context;
    fsm_->handle_event(LinkEvent::Connect, context);
    
    EXPECT_TRUE(state_changed);
    EXPECT_EQ(from_state, LinkState::Disconnected);
    EXPECT_EQ(to_state, LinkState::Connecting);
    EXPECT_EQ(fsm_->get_current_state(), LinkState::Connecting);
    EXPECT_TRUE(fsm_->is_connecting());
}

TEST_F(LinkFsmTest, ConnectionSuccessFromConnecting) {
    bool state_changed = false;
    
    fsm_->set_state_callback([&](LinkState from, LinkState to) {
        state_changed = true;
    });
    
    // First transition to connecting
    LinkContext context;
    fsm_->handle_event(LinkEvent::Connect, context);
    
    // Then to connected
    state_changed = false;
    fsm_->handle_event(LinkEvent::ConnectionSuccess, context);
    
    EXPECT_TRUE(state_changed);
    EXPECT_EQ(fsm_->get_current_state(), LinkState::Connected);
    EXPECT_TRUE(fsm_->is_connected());
}

TEST_F(LinkFsmTest, ConnectionFailureFromConnecting) {
    bool state_changed = false;
    
    fsm_->set_state_callback([&](LinkState from, LinkState to) {
        state_changed = true;
    });
    
    // First transition to connecting
    LinkContext context;
    fsm_->handle_event(LinkEvent::Connect, context);
    
    // Then to error
    state_changed = false;
    context.error_message = "Connection timeout";
    fsm_->handle_event(LinkEvent::ConnectionFailure, context);
    
    EXPECT_TRUE(state_changed);
    EXPECT_EQ(fsm_->get_current_state(), LinkState::Error);
    EXPECT_TRUE(fsm_->is_error());
}

TEST_F(LinkFsmTest, DisconnectFromConnected) {
    bool state_changed = false;
    
    fsm_->set_state_callback([&](LinkState from, LinkState to) {
        state_changed = true;
    });
    
    // First transition to connected
    LinkContext context;
    fsm_->handle_event(LinkEvent::Connect, context);
    fsm_->handle_event(LinkEvent::ConnectionSuccess, context);
    
    // Then to disconnected
    state_changed = false;
    fsm_->handle_event(LinkEvent::Disconnect, context);
    
    EXPECT_TRUE(state_changed);
    EXPECT_EQ(fsm_->get_current_state(), LinkState::Disconnected);
    EXPECT_TRUE(fsm_->is_disconnected());
}

TEST_F(LinkFsmTest, EventCallbacks) {
    bool event_received = false;
    LinkEvent received_event;
    
    fsm_->set_event_callback([&](LinkEvent event, const LinkContext& ctx) {
        event_received = true;
        received_event = event;
    });
    
    LinkContext context;
    fsm_->handle_event(LinkEvent::Connect, context);
    
    EXPECT_TRUE(event_received);
    EXPECT_EQ(received_event, LinkEvent::Connect);
}