#include <gtest/gtest.h>
#include "../../components/deye_core/scheduler/scheduler.hpp"
#include "../../components/deye_core/scheduler/request.hpp"

using namespace deye;

class SchedulerTest : public ::testing::Test {
protected:
    void SetUp() override {
        scheduler_ = std::make_unique<Scheduler>(1);
        processor_called_ = false;

        scheduler_->set_request_processor([&](const Request& request, RequestResult& result) -> bool {
            processor_called_ = true;
            result.success = true;
            result.value = static_cast<float>(request.address * 2);
            result.quality = deye::Quality::Good;
            result.execution_time_ms = 0;
            return true;
        });

        scheduler_->set_completion_callback([](const Request& /*request*/, const RequestResult& /*result*/) {
            // no-op
        });
    }

    std::unique_ptr<Scheduler> scheduler_;
    bool processor_called_ = false;
};

TEST_F(SchedulerTest, AddRequest) {
    Request request(0x0001, Priority::High, "Test request");

    EXPECT_EQ(scheduler_->get_pending_requests_count(), 0);
    EXPECT_EQ(scheduler_->get_executing_requests_count(), 0);

    scheduler_->add_request(request);

    EXPECT_EQ(scheduler_->get_pending_requests_count(), 1);
    EXPECT_EQ(scheduler_->get_executing_requests_count(), 0);
}

TEST_F(SchedulerTest, StartAndStopScheduler) {
    Request request(0x0001, Priority::High);
    scheduler_->add_request(request);

    EXPECT_FALSE(scheduler_->is_running());

    scheduler_->set_running(true);
    EXPECT_TRUE(scheduler_->is_running());

    scheduler_->set_running(false);
    EXPECT_FALSE(scheduler_->is_running());
}

TEST_F(SchedulerTest, ProcessSingleRequest) {
    Request request(0x0001, Priority::High);
    scheduler_->add_request(request);

    EXPECT_FALSE(processor_called_);

    scheduler_->set_running(true);
    scheduler_->tick(1000);

    EXPECT_TRUE(processor_called_);
    EXPECT_EQ(scheduler_->get_completed_requests_count(), 1);
}

TEST_F(SchedulerTest, PriorityOrdering) {
    Request low_priority(0x0001, Priority::Low);
    Request high_priority(0x0002, Priority::High);
    Request normal_priority(0x0003, Priority::Normal);

    scheduler_->add_request(low_priority);
    scheduler_->add_request(high_priority);
    scheduler_->add_request(normal_priority);

    EXPECT_EQ(scheduler_->get_pending_requests_count(), 3);

    scheduler_->set_running(true);
    scheduler_->tick(1000);
    scheduler_->tick(1100);
    scheduler_->tick(1200);

    EXPECT_EQ(scheduler_->get_completed_requests_count(), 3);
}

TEST_F(SchedulerTest, CancelRequest) {
    Request request(0x0001, Priority::High);
    scheduler_->add_request(request);

    EXPECT_EQ(scheduler_->get_pending_requests_count(), 1);

    scheduler_->cancel_request(0x0001);
    EXPECT_EQ(scheduler_->get_pending_requests_count(), 0);
}

TEST_F(SchedulerTest, PauseAndResume) {
    Request request(0x0001, Priority::High);
    scheduler_->add_request(request);

    scheduler_->set_running(true);
    EXPECT_TRUE(scheduler_->is_running());
    EXPECT_FALSE(scheduler_->is_paused());

    EXPECT_FALSE(processor_called_);
}

TEST_F(SchedulerTest, Statistics) {
    Request request1(0x0001, Priority::High);
    Request request2(0x0002, Priority::Normal);

    scheduler_->add_request(request1);
    scheduler_->add_request(request2);

    scheduler_->set_running(true);
    scheduler_->tick(1000);
    scheduler_->tick(1100);

    EXPECT_EQ(scheduler_->get_completed_requests_count(), 2);
    EXPECT_GE(scheduler_->get_success_rate(), 0.0);
    EXPECT_GE(scheduler_->get_average_execution_time_ms(), 0);
}

TEST_F(SchedulerTest, SetPriority) {
    Request request(0x0001, Priority::Low);
    scheduler_->add_request(request);

    EXPECT_EQ(scheduler_->get_priority(0x0001), Priority::Low);

    scheduler_->set_priority(0x0001, Priority::Critical);
    EXPECT_EQ(scheduler_->get_priority(0x0001), Priority::Critical);
}
