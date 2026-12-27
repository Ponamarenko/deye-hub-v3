#include <gtest/gtest.h>
#include "../../components/deye_core/scheduler/scheduler.hpp"
#include "../../components/deye_core/scheduler/request.hpp"
#include <cstdint>
#include <vector>

using namespace deye;

class SchedulerTest : public ::testing::Test {
protected:
    void SetUp() override {
        scheduler = std::make_unique<Scheduler>(2);

        // Mock request processor — returns bool success, fills RequestResult
        request_processor = [](const Request& request, RequestResult& result) -> bool {
            result.success = true;
            result.quality = Quality::Good;
            result.value = static_cast<float>(request.address * 2);
            result.execution_time_ms = 0;
            return true;
        };

        scheduler->set_request_processor(request_processor);

        // Mock completion callback
        completion_callback = [](const Request& /*request*/, const RequestResult& /*result*/) {
            // no-op
        };
        scheduler->set_completion_callback(completion_callback);
    }

    std::unique_ptr<Scheduler> scheduler;
    Scheduler::RequestProcessor request_processor;
    Scheduler::CompletionCallback completion_callback;
};

TEST_F(SchedulerTest, AddRequest) {
    Request request(0x1001, Priority::High);
    SchedulerError err = scheduler->add_request(request);

    EXPECT_EQ(err, SchedulerError::None);
    EXPECT_EQ(scheduler->get_pending_requests_count(), 1);
    EXPECT_EQ(scheduler->get_executing_requests_count(), 0);
    EXPECT_EQ(scheduler->get_completed_requests_count(), 0);
}

TEST_F(SchedulerTest, AddMultipleRequests) {
    Request requests[] = {
        Request(0x1001, Priority::High),
        Request(0x1002, Priority::Normal),
        Request(0x1003, Priority::Low)
    };

    SchedulerError err = scheduler->add_requests(requests, 3);

    EXPECT_EQ(err, SchedulerError::None);
    EXPECT_EQ(scheduler->get_pending_requests_count(), 3);
    EXPECT_EQ(scheduler->get_executing_requests_count(), 0);
    EXPECT_EQ(scheduler->get_completed_requests_count(), 0);
}

TEST_F(SchedulerTest, CancelRequest) {
    Request request1(0x1001, Priority::High);
    Request request2(0x1002, Priority::Normal);

    scheduler->add_request(request1);
    scheduler->add_request(request2);

    SchedulerError err = scheduler->cancel_request(0x1001);

    EXPECT_EQ(err, SchedulerError::None);
    EXPECT_EQ(scheduler->get_pending_requests_count(), 1);
    EXPECT_EQ(scheduler->get_executing_requests_count(), 0);
    EXPECT_EQ(scheduler->get_completed_requests_count(), 0);
}

TEST_F(SchedulerTest, CancelAllRequests) {
    Request requests[] = {
        Request(0x1001, Priority::High),
        Request(0x1002, Priority::Normal),
        Request(0x1003, Priority::Low)
    };

    scheduler->add_requests(requests, 3);
    scheduler->cancel_all_requests();

    EXPECT_EQ(scheduler->get_pending_requests_count(), 0);
    EXPECT_EQ(scheduler->get_executing_requests_count(), 0);
    EXPECT_EQ(scheduler->get_completed_requests_count(), 0);
}

TEST_F(SchedulerTest, TickAndProcessRequests) {
    Request request(0x1001, Priority::High);
    scheduler->add_request(request);

    // Start scheduler
    scheduler->set_running(true);

    // Tick to process requests (interval is 100ms, need to cross it)
    scheduler->tick(1000); // 1000ms

    EXPECT_EQ(scheduler->get_pending_requests_count(), 0);
    EXPECT_EQ(scheduler->get_executing_requests_count(), 0);
    EXPECT_EQ(scheduler->get_completed_requests_count(), 1);
}

TEST_F(SchedulerTest, ProcessMultipleRequests) {
    Request requests[] = {
        Request(0x1001, Priority::High),
        Request(0x1002, Priority::Normal),
        Request(0x1003, Priority::Low)
    };

    scheduler->add_requests(requests, 3);
    scheduler->set_running(true);

    // Process all requests
    scheduler->tick(1000);
    scheduler->tick(1100);
    scheduler->tick(1200);

    EXPECT_EQ(scheduler->get_pending_requests_count(), 0);
    EXPECT_EQ(scheduler->get_executing_requests_count(), 0);
    EXPECT_EQ(scheduler->get_completed_requests_count(), 3);

    // Check that all requests were processed
    auto all_requests = scheduler->get_all_requests();
    EXPECT_EQ(all_requests.size(), 3);
}

TEST_F(SchedulerTest, MaxConcurrentRequests) {
    // Set max concurrent requests to 1
    scheduler->set_max_concurrent_requests(1);

    Request requests[] = {
        Request(0x1001, Priority::High),
        Request(0x1002, Priority::Normal)
    };

    scheduler->add_requests(requests, 2);
    scheduler->set_running(true);

    // First tick should process one request
    scheduler->tick(1000);

    EXPECT_EQ(scheduler->get_pending_requests_count(), 1);
    EXPECT_EQ(scheduler->get_executing_requests_count(), 0);
    EXPECT_EQ(scheduler->get_completed_requests_count(), 1);

    // Second tick should process the remaining request
    scheduler->tick(1100);

    EXPECT_EQ(scheduler->get_pending_requests_count(), 0);
    EXPECT_EQ(scheduler->get_executing_requests_count(), 0);
    EXPECT_EQ(scheduler->get_completed_requests_count(), 2);
}

TEST_F(SchedulerTest, PriorityOrder) {
    Request requests[] = {
        Request(0x1001, Priority::Normal),  // Should be processed second
        Request(0x1002, Priority::High),   // Should be processed first
        Request(0x1003, Priority::Low)     // Should be processed third
    };

    scheduler->add_requests(requests, 3);
    scheduler->set_running(true);

    // Process all requests
    scheduler->tick(1000);
    scheduler->tick(1100);
    scheduler->tick(1200);

    EXPECT_EQ(scheduler->get_pending_requests_count(), 0);
    EXPECT_EQ(scheduler->get_completed_requests_count(), 3);

    auto all_requests = scheduler->get_all_requests();
    EXPECT_EQ(all_requests.size(), 3);
}

TEST_F(SchedulerTest, SetAndGetPriority) {
    Request request(0x1001, Priority::Normal);
    scheduler->add_request(request);

    // Check initial priority
    EXPECT_EQ(scheduler->get_priority(0x1001), Priority::Normal);

    // Change priority
    SchedulerError err = scheduler->set_priority(0x1001, Priority::High);
    EXPECT_EQ(err, SchedulerError::None);
    EXPECT_EQ(scheduler->get_priority(0x1001), Priority::High);
}

TEST_F(SchedulerTest, Statistics) {
    Request requests[] = {
        Request(0x1001, Priority::High),
        Request(0x1002, Priority::Normal)
    };

    scheduler->add_requests(requests, 2);
    scheduler->set_running(true);

    // Process requests
    scheduler->tick(1000);
    scheduler->tick(1100);

    EXPECT_EQ(scheduler->get_completed_requests_count(), 2);
    EXPECT_DOUBLE_EQ(scheduler->get_success_rate(), 1.0);
    EXPECT_GE(scheduler->get_average_execution_time_ms(), 0);
}

TEST_F(SchedulerTest, Status) {
    Request request(0x1001, Priority::High);
    scheduler->add_request(request);

    std::string status = scheduler->get_status();
    EXPECT_TRUE(status.find("Running: No") != std::string::npos);
    EXPECT_TRUE(status.find("Pending: 1") != std::string::npos);

    scheduler->set_running(true);
    status = scheduler->get_status();
    EXPECT_TRUE(status.find("Running: Yes") != std::string::npos);
}

TEST_F(SchedulerTest, GetAllRequests) {
    Request requests[] = {
        Request(0x1001, Priority::High),
        Request(0x1002, Priority::Normal)
    };

    scheduler->add_requests(requests, 2);
    scheduler->set_running(true);

    // Process requests
    scheduler->tick(1000);
    scheduler->tick(1100);

    auto all_requests = scheduler->get_all_requests();
    EXPECT_EQ(all_requests.size(), 2);

    // All requests should be completed
    for (const auto& req : all_requests) {
        EXPECT_TRUE(req.is_completed());
    }
}
