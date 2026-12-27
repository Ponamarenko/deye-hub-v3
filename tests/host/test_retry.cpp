#include <gtest/gtest.h>
#include "../../components/deye_core/link/retry_policy.hpp"

using namespace deye;

class RetryTest : public ::testing::Test {
protected:
    void SetUp() override {
        policy = new RetryPolicy();
    }

    void TearDown() override {
        delete policy;
    }

    RetryPolicy* policy;
};

TEST_F(RetryTest, DefaultConfig) {
    RetryPolicy::Config config = policy->get_config();
    EXPECT_EQ(config.max_retries, 3);
    EXPECT_EQ(config.base_delay_ms, 1000);
    EXPECT_EQ(config.max_delay_ms, 30000);
    EXPECT_DOUBLE_EQ(config.jitter_factor, 0.1);
    EXPECT_EQ(config.backoff_multiplier, 2);
}

TEST_F(RetryTest, ShouldRetry) {
    EXPECT_TRUE(policy->should_retry(0));
    EXPECT_TRUE(policy->should_retry(1));
    EXPECT_TRUE(policy->should_retry(2));
    EXPECT_FALSE(policy->should_retry(3));
    EXPECT_FALSE(policy->should_retry(10));
}

TEST_F(RetryTest, GetNextDelayMs) {
    // Disable deterministic jitter to assert exact exponential backoff.
    policy->set_config(RetryPolicy::Config{3, 1000, 30000, 0.0, 2});

    // Attempt 0: no delay
    EXPECT_EQ(policy->get_next_delay_ms(0), 0);

    // Attempt 1: base delay
    EXPECT_EQ(policy->get_next_delay_ms(1), 1000);

    // Attempt 2: base * multiplier
    EXPECT_EQ(policy->get_next_delay_ms(2), 2000);

    // Attempt 3: base * multiplier^2
    EXPECT_EQ(policy->get_next_delay_ms(3), 4000);

    // Clamp to max delay
    EXPECT_LE(policy->get_next_delay_ms(100), 30000);
}

TEST_F(RetryTest, DefaultConfigAppliesDeterministicJitter) {
    // Default jitter_factor is 0.1: delay = backoff * 1.1, clamped to max_delay_ms.
    EXPECT_EQ(policy->get_next_delay_ms(0), 0);
    EXPECT_EQ(policy->get_next_delay_ms(1), 1100);
    EXPECT_EQ(policy->get_next_delay_ms(2), 2200);
    EXPECT_LE(policy->get_next_delay_ms(100), 30000);
}

TEST_F(RetryTest, Reset) {
    policy->set_config(RetryPolicy::Config{5, 500, 5000, 0.0, 2});
    EXPECT_TRUE(policy->should_retry(4));
    policy->reset();
    // After reset, should_retry still works based on attempt count, not internal state
    EXPECT_TRUE(policy->should_retry(0));
}

TEST_F(RetryTest, CustomConfig) {
    RetryPolicy::Config config{2, 100, 1000, 0.0, 3};
    policy->set_config(config);

    RetryPolicy::Config retrieved = policy->get_config();
    EXPECT_EQ(retrieved.max_retries, 2);
    EXPECT_EQ(retrieved.base_delay_ms, 100);
    EXPECT_EQ(retrieved.max_delay_ms, 1000);
    EXPECT_DOUBLE_EQ(retrieved.jitter_factor, 0.0);
    EXPECT_EQ(retrieved.backoff_multiplier, 3);
}

TEST_F(RetryTest, MaxDelayClamp) {
    RetryPolicy::Config config{10, 100, 500, 0.0, 2};
    policy->set_config(config);

    // 100 * 2^2 = 400, *2^3 = 800 > 500, so clamped to 500
    EXPECT_LE(policy->get_next_delay_ms(5), 500);
}
