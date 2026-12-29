#include <gtest/gtest.h>
#include "../../components/deye_core/link/link_fsm.hpp"
#include "../../components/deye_core/link/retry_policy.hpp"

using namespace deye;

class LinkFsmTest : public ::testing::Test {
protected:
    void SetUp() override {
        retry_policy_ = new RetryPolicy();
        fsm_ = new LinkFsm(retry_policy_);

        state_changed = false;
        from_state = LinkState::Disconnected;
        to_state = LinkState::Disconnected;
    }

    void TearDown() override {
        delete fsm_;
        delete retry_policy_;
    }

    static void state_callback(LinkState from, LinkState to, void* user_data) {
        LinkFsmTest* test = static_cast<LinkFsmTest*>(user_data);
        test->state_changed = true;
        test->from_state = from;
        test->to_state = to;
    }

    RetryPolicy* retry_policy_;
    LinkFsm* fsm_;

    bool state_changed;
    LinkState from_state;
    LinkState to_state;
};

TEST_F(LinkFsmTest, InitialStateIsDisconnected) {
    EXPECT_EQ(fsm_->get_current_state(), LinkState::Disconnected);
    EXPECT_TRUE(fsm_->is_disconnected());
    EXPECT_FALSE(fsm_->is_connected());
    EXPECT_FALSE(fsm_->is_connecting());
    EXPECT_FALSE(fsm_->is_error());
}

TEST_F(LinkFsmTest, ConnectEventFromDisconnected) {
    fsm_->set_state_callback(state_callback, this);

    LinkContext context{};
    fsm_->handle_event(LinkEvent::Connect, context);

    EXPECT_TRUE(state_changed);
    EXPECT_EQ(from_state, LinkState::Disconnected);
    EXPECT_EQ(to_state, LinkState::Connecting);
    EXPECT_EQ(fsm_->get_current_state(), LinkState::Connecting);
    EXPECT_TRUE(fsm_->is_connecting());
}

TEST_F(LinkFsmTest, ConnectionSuccessFromConnectingGoesToQuiet) {
    fsm_->set_state_callback(state_callback, this);

    // First transition to connecting
    LinkContext context{};
    fsm_->handle_event(LinkEvent::Connect, context);
    EXPECT_EQ(fsm_->get_current_state(), LinkState::Connecting);

    // Then to quiet (not directly connected)
    state_changed = false;
    fsm_->handle_event(LinkEvent::ConnectionSuccess, context);
    EXPECT_TRUE(state_changed);
    EXPECT_EQ(fsm_->get_current_state(), LinkState::Quiet);
    EXPECT_TRUE(fsm_->is_quiet());
    EXPECT_FALSE(fsm_->is_connected());

    // QuietDone -> connected
    state_changed = false;
    fsm_->handle_event(LinkEvent::QuietDone, context);
    EXPECT_TRUE(state_changed);
    EXPECT_EQ(fsm_->get_current_state(), LinkState::Connected);
    EXPECT_TRUE(fsm_->is_connected());
}

TEST_F(LinkFsmTest, ConnectionFailureFromConnectingGoesToCooldown) {
    fsm_->set_state_callback(state_callback, this);

    // First transition to connecting
    LinkContext context{};
    fsm_->handle_event(LinkEvent::Connect, context);

    // Then to cooldown (not error)
    state_changed = false;
    context.error_message = "Connection timeout";
    fsm_->handle_event(LinkEvent::ConnectionFailure, context);

    EXPECT_TRUE(state_changed);
    EXPECT_EQ(fsm_->get_current_state(), LinkState::Cooldown);
    EXPECT_TRUE(fsm_->is_cooldown());
    EXPECT_FALSE(fsm_->is_error());
}

TEST_F(LinkFsmTest, DisconnectFromConnected) {
    fsm_->set_state_callback(state_callback, this);

    // First transition to connected
    LinkContext context{};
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

    fsm_->set_event_callback([](LinkEvent /*event*/, const LinkContext& /*ctx*/, void* user_data) {
        bool* received = static_cast<bool*>(user_data);
        *received = true;
    }, &event_received);

    LinkContext context{};
    fsm_->handle_event(LinkEvent::Connect, context);

    EXPECT_TRUE(event_received);
}
