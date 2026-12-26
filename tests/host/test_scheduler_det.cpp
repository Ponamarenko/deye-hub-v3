#include <gtest/gtest.h>
#include "../../components/deye_core/scheduler/scheduler.hpp"
#include "../../components/deye_core/scheduler/request.hpp"
#include <chrono>
#include <memory>

using namespace deye;

class SchedulerTest : public ::testing::Test {
protected:
    void SetUp() override {
        scheduler = std::make_unique<Scheduler>(2);
        
        // Mock request processor
        request_processor = [](const Request& request) -> std::shared_ptr<Request> {
            auto result = std::make_shared<Request>(request.address);
            result->mark_completed(RequestResult{true, static_cast<float>(request.address * 2), deye::Quality::Good, "", std::chrono::steady_clock::now()});
            return result;
        };
        
        scheduler->set_request_processor(request_processor);
        
        // Mock completion callback
        completion_callback = [this](const Request& request, const RequestResult& result) {
            last_completed_address = request.address;
            last_result = result;
        };
        scheduler->set_completion_callback(completion_callback);
    }
    
    std::unique_ptr<Scheduler> scheduler;
    Scheduler::RequestProcessor request_processor;
    Scheduler::CompletionCallback completion_callback;
    uint16_t last_completed_address = 0;
    RequestResult last_result;
};

TEST_F(SchedulerTest, AddRequest) {
    Request request(0x1001, Priority::High);
    scheduler->add_request(request);
    
    EXPECT_EQ(scheduler->get_pending_requests_count(), 1);
    EXPECT_EQ(scheduler->get_executing_requests_count(), 0);
    EXPECT_EQ(scheduler->get_completed_requests_count(), 0);
}

TEST_F(SchedulerTest, AddMultipleRequests) {
    std::vector<Request> requests = {
        Request(0x1001, Priority::High),
        Request(0x1002, Priority::Normal),
        Request(0x1003, Priority::Low)
    };
    
    scheduler->add_requests(requests);
    
    EXPECT_EQ(scheduler->get_pending_requests_count(), 3);
    EXPECT_EQ(scheduler->get_executing_requests_count(), 0);
    EXPECT_EQ(scheduler->get_completed_requests_count(), 0);
}

TEST_F(SchedulerTest, CancelRequest) {
    Request request1(0x1001, Priority::High);
    Request request2(0x1002, Priority::Normal);
    
    scheduler->add_request(request1);
    scheduler->add_request(request2);
    
    scheduler->cancel_request(0x1001);
    
    EXPECT_EQ(scheduler->get_pending_requests_count(), 1);
    EXPECT_EQ(scheduler->get_executing_requests_count(), 0);
    EXPECT_EQ(scheduler->get_completed_requests_count(), 0);
}

TEST_F(SchedulerTest, CancelAllRequests) {
    std::vector<Request> requests = {
        Request(0x1001, Priority::High),
        Request(0x1002, Priority::Normal),
        Request(0x1003, Priority::Low)
    };
    
    scheduler->add_requests(requests);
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
    
    // Tick to process requests
    scheduler->tick(1000); // 1000ms
    
    EXPECT_EQ(scheduler->get_pending_requests_count(), 0);
    EXPECT_EQ(scheduler->get_executing_requests_count(), 0);
    EXPECT_EQ(scheduler->get_completed_requests_count(), 1);
    EXPECT_EQ(last_completed_address, 0x1001);
    EXPECT_TRUE(last_result.success);
    EXPECT_EQ(last_result.get_value<float>(), 8194.0f); // 0x1001 (4097 decimal) * 2 = 8194
}

TEST_F(SchedulerTest, ProcessMultipleRequests) {
    std::vector<Request> requests = {
        Request(0x1001, Priority::High),
        Request(0x1002, Priority::Normal),
        Request(0x1003, Priority::Low)
    };
    
    scheduler->add_requests(requests);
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
    
    std::vector<Request> requests = {
        Request(0x1001, Priority::High),
        Request(0x1002, Priority::Normal)
    };
    
    scheduler->add_requests(requests);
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
    std::vector<Request> requests = {
        Request(0x1001, Priority::Normal),  // Should be processed second
        Request(0x1002, Priority::High),   // Should be processed first
        Request(0x1003, Priority::Low)     // Should be processed third
    };
    
    scheduler->add_requests(requests);
    scheduler->set_running(true);
    
    // Process all requests
    scheduler->tick(1000);
    scheduler->tick(1100);
    scheduler->tick(1200);
    
    // Check processing order (based on completion callbacks)
    EXPECT_EQ(last_completed_address, 0x1003); // Last completed should be low priority
    
    auto all_requests = scheduler->get_all_requests();
    EXPECT_EQ(all_requests.size(), 3);
}

TEST_F(SchedulerTest, SetAndGetPriority) {
    Request request(0x1001, Priority::Normal);
    scheduler->add_request(request);
    
    // Check initial priority
    EXPECT_EQ(scheduler->get_priority(0x1001), Priority::Normal);
    
    // Change priority
    scheduler->set_priority(0x1001, Priority::High);
    EXPECT_EQ(scheduler->get_priority(0x1001), Priority::High);
}

TEST_F(SchedulerTest, Statistics) {
    std::vector<Request> requests = {
        Request(0x1001, Priority::High),
        Request(0x1002, Priority::Normal)
    };
    
    scheduler->add_requests(requests);
    scheduler->set_running(true);
    
    // Process requests
    scheduler->tick(1000);
    scheduler->tick(1100);
    
    // All requests completed successfully
    EXPECT_EQ(scheduler->get_completed_requests_count(), 2);
    EXPECT_EQ(scheduler->get_success_rate(), 1.0);
    // Synchronous processing may result in 0ms execution time
    EXPECT_GE(scheduler->get_average_execution_time().count(), 0);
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
    std::vector<Request> requests = {
        Request(0x1001, Priority::High),
        Request(0x1002, Priority::Normal)
    };
    
    scheduler->add_requests(requests);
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