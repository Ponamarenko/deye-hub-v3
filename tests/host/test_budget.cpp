#include <gtest/gtest.h>
#include "../../components/deye_core/link/transport_budget.hpp"

using namespace deye;

class BudgetTest : public ::testing::Test {
protected:
    void SetUp() override {
        budget = new TransportBudget();
    }

    void TearDown() override {
        delete budget;
    }

    TransportBudget* budget;
};

TEST_F(BudgetTest, DefaultLimits) {
    TransportBudget::Limits limits = budget->get_limits();
    EXPECT_EQ(limits.max_bytes_per_minute, 1024);
    EXPECT_EQ(limits.max_bytes_per_hour, 1024 * 60);
    EXPECT_EQ(limits.max_bytes_per_day, 1024 * 60 * 24);
    EXPECT_EQ(limits.max_requests_per_minute, 10);
    EXPECT_EQ(limits.max_requests_per_hour, 600);
    EXPECT_EQ(limits.max_requests_per_day, 14400);
}

TEST_F(BudgetTest, CanSendWithinBudget) {
    EXPECT_TRUE(budget->can_send(100, 1));
    budget->record_send(100, 1);
    EXPECT_TRUE(budget->can_send(100, 1));
}

TEST_F(BudgetTest, CanSendExceedsBudget) {
    // Fill budget
    for (int i = 0; i < 10; ++i) {
        budget->record_send(100, 1);
    }
    // 10 requests of 100 bytes = 1000 bytes, 10 requests used
    // Should still allow 24 bytes and 0 more requests... actually 1024-1000=24 bytes
    EXPECT_FALSE(budget->can_send(100, 1));
    EXPECT_TRUE(budget->can_send(10, 0));
}

TEST_F(BudgetTest, CanReceive) {
    EXPECT_TRUE(budget->can_receive(100));
    budget->record_receive(100);
    EXPECT_TRUE(budget->can_receive(100));
}

TEST_F(BudgetTest, RecordAndGetUsage) {
    budget->record_send(500, 2);
    budget->record_receive(300);

    TransportBudget::Usage usage = budget->get_usage();
    EXPECT_EQ(usage.bytes_sent, 500);
    EXPECT_EQ(usage.bytes_received, 300);
    EXPECT_EQ(usage.requests_sent, 2);
}

TEST_F(BudgetTest, ResetUsage) {
    budget->record_send(1000, 5);
    budget->reset_usage();

    TransportBudget::Usage usage = budget->get_usage();
    EXPECT_EQ(usage.bytes_sent, 0);
    EXPECT_EQ(usage.bytes_received, 0);
    EXPECT_EQ(usage.requests_sent, 0);
}

TEST_F(BudgetTest, CustomLimits) {
    TransportBudget::Limits limits{500, 5000, 50000, 5, 50, 500};
    TransportBudget custom_budget(limits);

    EXPECT_TRUE(custom_budget.can_send(100, 1));
    EXPECT_FALSE(custom_budget.can_send(600, 1));
    EXPECT_TRUE(custom_budget.can_send(100, 5));
    EXPECT_FALSE(custom_budget.can_send(100, 6));
}
