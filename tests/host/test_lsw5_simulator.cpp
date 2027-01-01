#include <gtest/gtest.h>
#include <memory>
#include <chrono>
#include <thread>
#include <fstream>
#include "../../sim/lsw5_simulator.hpp"

using namespace deye;

class Lsw5SimulatorTest : public ::testing::Test {
protected:
    void SetUp() override {
        simulator_ = std::make_unique<Lsw5Simulator>();
        frame_called_ = false;
        received_frame_.clear();
        
        simulator_->set_frame_callback([&](const std::vector<uint8_t>& frame) {
            frame_called_ = true;
            received_frame_ = frame;
        });
        
        simulator_->set_log_callback([&](const std::string& message) {
            log_messages_.push_back(message);
        });
    }
    
    void TearDown() override {
        if (simulator_) {
            simulator_->stop();
        }
    }
    
    std::unique_ptr<Lsw5Simulator> simulator_;
    bool frame_called_ = false;
    std::vector<uint8_t> received_frame_;
    std::vector<std::string> log_messages_;
};

TEST_F(Lsw5SimulatorTest, InitialState) {
    EXPECT_FALSE(simulator_->is_running());
    EXPECT_EQ(simulator_->get_frames_received(), 0);
    EXPECT_EQ(simulator_->get_frames_sent(), 0);
    EXPECT_TRUE(simulator_->get_scenarios().empty());
}

TEST_F(Lsw5SimulatorTest, StartAndStop) {
    EXPECT_FALSE(simulator_->is_running());
    
    simulator_->start();
    EXPECT_TRUE(simulator_->is_running());
    
    simulator_->stop();
    EXPECT_FALSE(simulator_->is_running());
}

TEST_F(Lsw5SimulatorTest, StartAndStopWithPort) {
    EXPECT_FALSE(simulator_->is_running());
    
    simulator_->start(9999);  // Use different port
    EXPECT_TRUE(simulator_->is_running());
    
    simulator_->stop();
    EXPECT_FALSE(simulator_->is_running());
}

TEST_F(Lsw5SimulatorTest, SetDeviceId) {
    simulator_->set_device_id("test-device-123");
    
    // The device ID should be set (we can't directly test this without accessing private members)
    // But we can verify the simulator still works
    simulator_->start();
    EXPECT_TRUE(simulator_->is_running());
    simulator_->stop();
}

TEST_F(Lsw5SimulatorTest, AddScenario) {
    std::vector<uint8_t> request = {0x01, 0x02, 0x03};
    std::vector<uint8_t> response = {0x04, 0x05, 0x06};
    
    simulator_->add_scenario("test-scenario", request, response);
    
    auto scenarios = simulator_->get_scenarios();
    EXPECT_EQ(scenarios.size(), 1);
    EXPECT_EQ(scenarios[0], "test-scenario");
}

TEST_F(Lsw5SimulatorTest, LoadDefaultScenarios) {
    simulator_->load_default_scenarios();
    
    auto scenarios = simulator_->get_scenarios();
    EXPECT_GT(scenarios.size(), 0);
    
    // Check that some expected scenarios are loaded
    bool has_status_scenario = false;
    bool has_register_scenario = false;
    
    for (const auto& scenario : scenarios) {
        if (scenario.find("status") != std::string::npos) {
            has_status_scenario = true;
        }
        if (scenario.find("register") != std::string::npos) {
            has_register_scenario = true;
        }
    }
    
    EXPECT_TRUE(has_status_scenario || has_register_scenario);
}

TEST_F(Lsw5SimulatorTest, RunScenario) {
    // Add a test scenario
    std::vector<uint8_t> request = {0x01, 0x02, 0x03};
    std::vector<uint8_t> response = {0x04, 0x05, 0x06};
    
    simulator_->add_scenario("test-scenario", request, response);
    
    // Start simulator
    simulator_->start();
    
    // Run scenario
    simulator_->run_scenario("test-scenario");
    
    // Wait a bit for processing
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    simulator_->stop();
    
    // Check that frame callback was called
    EXPECT_TRUE(frame_called_);
    EXPECT_FALSE(received_frame_.empty());
}

TEST_F(Lsw5SimulatorTest, SendResponse) {
    // Start simulator
    simulator_->start();
    
    // Send a response manually
    std::vector<uint8_t> request = {0x01, 0x02, 0x03};
    std::vector<uint8_t> response = {0x04, 0x05, 0x06};
    
    simulator_->send_response(request, response);
    
    // Wait a bit for processing
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    simulator_->stop();
    
    // Check that frame callback was called
    EXPECT_TRUE(frame_called_);
    EXPECT_FALSE(received_frame_.empty());
}

TEST_F(Lsw5SimulatorTest, Statistics) {
    // Add and run a scenario
    std::vector<uint8_t> request = {0x01, 0x02, 0x03};
    std::vector<uint8_t> response = {0x04, 0x05, 0x06};
    
    simulator_->add_scenario("test-scenario", request, response);
    simulator_->start();
    simulator_->run_scenario("test-scenario");
    
    // Wait a bit for processing
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    simulator_->stop();
    
    // Check statistics
    EXPECT_GT(simulator_->get_frames_received(), 0);
    EXPECT_GT(simulator_->get_frames_sent(), 0);
}

TEST_F(Lsw5SimulatorTest, LogMessages) {
    // Add and run a scenario
    std::vector<uint8_t> request = {0x01, 0x02, 0x03};
    std::vector<uint8_t> response = {0x04, 0x05, 0x06};
    
    simulator_->add_scenario("test-scenario", request, response);
    simulator_->start();
    simulator_->run_scenario("test-scenario");
    
    // Wait a bit for processing
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    simulator_->stop();
    
    // Check that log messages were generated
    EXPECT_GT(log_messages_.size(), 0);
    
    // Check for expected log messages
    bool has_start_message = false;
    bool has_scenario_message = false;
    
    for (const auto& message : log_messages_) {
        if (message.find("started") != std::string::npos) {
            has_start_message = true;
        }
        if (message.find("scenario") != std::string::npos) {
            has_scenario_message = true;
        }
    }
    
    EXPECT_TRUE(has_start_message || has_scenario_message);
}

TEST_F(Lsw5SimulatorTest, NonExistentScenario) {
    simulator_->start();
    
    // Try to run non-existent scenario
    simulator_->run_scenario("non-existent-scenario");
    
    // Wait a bit for processing
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    simulator_->stop();
    
    // Should not crash, but might log an error
    EXPECT_TRUE(true);  // If we get here, no crash occurred
}

TEST_F(Lsw5SimulatorTest, ExtendedScenariosLoaded) {
    simulator_->load_default_scenarios();
    
    auto scenarios = simulator_->get_scenarios();
    
    // Check all required scenario types are present (AGENTS.md M2)
    std::vector<std::string> required = {
        "status_query", "register_read",
        "fast_1", "fast_2", "fast_3",
        "slow",
        "stale_seq",
        "backlog_1", "backlog_2",
        "silent",
        "truncated",
        "no_seq_echo"
    };
    
    for (const auto& req : required) {
        bool found = false;
        for (const auto& s : scenarios) {
            if (s == req) { found = true; break; }
        }
        EXPECT_TRUE(found) << "Missing required scenario: " << req;
    }
}

TEST_F(Lsw5SimulatorTest, GenerateMetricsTable) {
    simulator_->load_default_scenarios();
    
    // Use absolute path from test working directory
    std::string output = "sim-metrics.md";
    simulator_->generate_metrics_table(output);
    
    // Verify file was created
    std::ifstream in(output);
    EXPECT_TRUE(in.good()) << "Metrics file not created";
    
    std::string content((std::istreambuf_iterator<char>(in)),
                        std::istreambuf_iterator<char>());
    EXPECT_TRUE(content.find("Simulator Metrics") != std::string::npos);
    EXPECT_TRUE(content.find("fast_1") != std::string::npos);
    EXPECT_TRUE(content.find("stale_seq") != std::string::npos);
    EXPECT_TRUE(content.find("silent") != std::string::npos);
    EXPECT_TRUE(content.find("truncated") != std::string::npos);
    EXPECT_TRUE(content.find("no_seq_echo") != std::string::npos);
    
    // Clean up
    std::remove(output.c_str());
}