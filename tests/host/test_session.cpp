#include <gtest/gtest.h>

#include <cstdint>
#include <string>

// Mock ESP-IDF / FreeRTOS headers override real ones via include path order.
#include "esp_system.h"
#include "freertos/FreeRTOS.h"

#include "../../components/deye_web/session.hpp"

using namespace deye_web;

// Controlled mock time (microseconds), defined in mocks.cpp.
extern int64_t g_mock_us;

static void set_mock_time_ms(uint32_t ms) {
    g_mock_us = static_cast<int64_t>(ms) * 1000LL;
}

class SessionTest : public ::testing::Test {
protected:
    void SetUp() override {
        set_mock_time_ms(1000);
        SessionManager::instance().clear_all();
    }

    void TearDown() override {
        SessionManager::instance().clear_all();
    }
};

TEST_F(SessionTest, CreateSessionReturnsNonEmptyToken) {
    std::string token = SessionManager::instance().create_session(3600);
    ASSERT_FALSE(token.empty());
    EXPECT_EQ(token.size(), 64u);  // 32 bytes -> 64 hex chars
}

TEST_F(SessionTest, CreateSessionReturnsUniqueTokens) {
    std::string t1 = SessionManager::instance().create_session(3600);
    std::string t2 = SessionManager::instance().create_session(3600);
    ASSERT_FALSE(t1.empty());
    ASSERT_FALSE(t2.empty());
    EXPECT_NE(t1, t2);
}

TEST_F(SessionTest, ValidateCreatedSessionSucceeds) {
    std::string token = SessionManager::instance().create_session(3600);
    ASSERT_FALSE(token.empty());
    EXPECT_TRUE(SessionManager::instance().validate(token));
}

TEST_F(SessionTest, ValidateUnknownTokenFails) {
    EXPECT_FALSE(SessionManager::instance().validate("unknown_token"));
}

TEST_F(SessionTest, ValidateEmptyTokenFails) {
    EXPECT_FALSE(SessionManager::instance().validate(""));
}

TEST_F(SessionTest, InvalidateTokenMakesItInvalid) {
    std::string token = SessionManager::instance().create_session(3600);
    ASSERT_FALSE(token.empty());
    EXPECT_TRUE(SessionManager::instance().validate(token));
    SessionManager::instance().invalidate(token);
    EXPECT_FALSE(SessionManager::instance().validate(token));
}

TEST_F(SessionTest, HasAnySessionAfterCreate) {
    EXPECT_FALSE(SessionManager::instance().has_any_session());
    std::string token = SessionManager::instance().create_session(3600);
    ASSERT_FALSE(token.empty());
    EXPECT_TRUE(SessionManager::instance().has_any_session());
}

TEST_F(SessionTest, ClearAllRemovesAllSessions) {
    SessionManager::instance().create_session(3600);
    SessionManager::instance().create_session(3600);
    EXPECT_TRUE(SessionManager::instance().has_any_session());
    SessionManager::instance().clear_all();
    EXPECT_FALSE(SessionManager::instance().has_any_session());
}

TEST_F(SessionTest, TokenIsHexCharactersOnly) {
    std::string token = SessionManager::instance().create_session(3600);
    ASSERT_FALSE(token.empty());
    for (char c : token) {
        EXPECT_TRUE((c >= '0' && c <= '9') ||
                    (c >= 'a' && c <= 'f'));
    }
}

TEST_F(SessionTest, SessionExpiresAfterTtl) {
    std::string token = SessionManager::instance().create_session(5);  // 5 seconds
    ASSERT_FALSE(token.empty());
    EXPECT_TRUE(SessionManager::instance().validate(token));

    // Advance time by 6 seconds (past TTL).
    set_mock_time_ms(1000 + 6000);
    EXPECT_FALSE(SessionManager::instance().validate(token));
}

TEST_F(SessionTest, SessionStillValidBeforeTtl) {
    std::string token = SessionManager::instance().create_session(3600);
    ASSERT_FALSE(token.empty());

    // Advance time by 1 second (well within TTL).
    set_mock_time_ms(1000 + 1000);
    EXPECT_TRUE(SessionManager::instance().validate(token));
}
