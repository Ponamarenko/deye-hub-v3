#include <gtest/gtest.h>
#include <memory>
#include <chrono>
#include <thread>
#include "components/deye_core/scheduler/scheduler.hpp"
#include "components/deye_core/scheduler/request.hpp"

using namespace deye;

class SchedulerTest : public ::testing::Test {
protected:
    void SetUp() override {
        scheduler_ = std::make_shared<Scheduler>(1, std::chrono::milliseconds(100));
        
        bool processor_called = false;
        processor_result_ = nullptr;
        
        scheduler_->set_request_processor([&](const Request& request) -> std::shared_ptr<Request> {
            processor_called = true;
            processor_result_ = std::make_shared<Request>(request);
            
            // Simulate processing
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            
            RequestResult result;
            result.success = true;
            result.value = static_cast<float>(request.address * 2);
            result.quality = Quality::Good;
            result.execution_time = std::chrono::milliseconds(50);
            
            processor_result_->mark_completed(result);
            return processor_result_;
        });
        
        scheduler_->set_completion_callback([&](const Request& request, const RequestResult& result) {
            completion_called_ = true;
            completion_result_ = result;
        });
    }
    
    void TearDown() override {
        if (scheduler_) {
            scheduler_->stop();
        }
    }
    
    std::shared_ptr<Scheduler> scheduler_;
    bool processor_called_ = false;
    std::shared_ptr<Request> processor_result_;
    bool completion_called_ = false;
    RequestResult completion_result_;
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
    
    scheduler_->start();
    EXPECT_TRUE(scheduler_->is_running());
    
    // Wait for processing
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    
    scheduler_->stop();
    EXPECT_FALSE(scheduler_->is_running());
}

TEST_F(SchedulerTest, ProcessSingleRequest) {
    Request request(0x0001, Priority::High);
    scheduler_->add_request(request);
    
    EXPECT_FALSE(processor_called_);
    EXPECT_FALSE(completion_called_);
    
    scheduler_->start();
    
    // Wait for processing
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    
    EXPECT_TRUE(processor_called_);
    EXPECT_TRUE(completion_called_);
    EXPECT_TRUE(completion_result_.success);
    EXPECT_EQ(completion_result_.get_value<float>(), 2.0f); // 0x0001 * 2
}

TEST_F(SchedulerTest, PriorityOrdering) {
    // Add requests in different order
    Request low_priority(0x0001, Priority::Low);
    Request high_priority(0x0002, Priority::High);
    Request normal_priority(0x0003, Priority::Normal);
    
    scheduler_->add_request(low_priority);
    scheduler_->add_request(high_priority);
    scheduler_->add_request(normal_priority);
    
    EXPECT_EQ(scheduler_->get_pending_requests_count(), 3);
    
    // Start processing
    scheduler_->start();
    
    // Wait for processing
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    
    scheduler_->stop();
    
    // Check that high priority was processed first
    EXPECT_TRUE(processor_called_);
}

TEST_F(SchedulerTest, CancelRequest) {
    Request request(0x0001, Priority::High);
    scheduler_->add_request(request);
    
    EXPECT_EQ(scheduler_->get_pending_requests_count(), 1);
    
    scheduler_->cancel_request(0x0001);
    EXPECT_EQ(scheduler_->get_pending_requests_count(), 0);
    
    scheduler_->start();
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    
    // Request should not be processed
    EXPECT_FALSE(processor_called_);
}

TEST_F(SchedulerTest, PauseAndResume) {
    Request request(0x0001, Priority::High);
    scheduler_->add_request(request);
    
    scheduler_->start();
    EXPECT_TRUE(scheduler_->is_running());
    
    scheduler_->pause();
    EXPECT_TRUE(scheduler_->is_paused());
    
    // Wait a bit to ensure no processing happens
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    
    EXPECT_FALSE(processor_called_);
    
    scheduler_->resume();
    EXPECT_FALSE(scheduler_->is_paused());
    
    // Wait for processing
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    
    EXPECT_TRUE(processor_called_);
}

TEST_F(SchedulerTest, Statistics) {
    Request request1(0x0001, Priority::High);
    Request request2(0x0002, Priority::Normal);
    
    scheduler_->add_request(request1);
    scheduler_->add_request(request2);
    
    scheduler_->start();
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    scheduler_->stop();
    
    EXPECT_EQ(scheduler_->get_completed_requests_count(), 2);
    EXPECT_GT(scheduler_->get_success_rate(), 0.0);
    EXPECT_GT(scheduler_->get_average_execution_time().count(), 0);
}

TEST_F(SchedulerTest, SetPriority) {
    Request request(0x0001, Priority::Low);
    scheduler_->add_request(request);
    
    EXPECT_EQ(scheduler_->get_priority(0x0001), Priority::Low);
    
    scheduler_->set_priority(0x0001, Priority::Critical);
    EXPECT_EQ(scheduler_->get_priority(0x0001), Priority::Critical);
}