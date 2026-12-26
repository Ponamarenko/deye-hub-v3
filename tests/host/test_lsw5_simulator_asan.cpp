#include <gtest/gtest.h>
#include "../../sim/lsw5_simulator.hpp"
#include <cstring>
#include <vector>

using namespace deye;

class Lsw5SimulatorASanTest : public ::testing::Test {
protected:
    void SetUp() override {
        simulator = std::make_unique<Lsw5Simulator>();
    }
    
    std::unique_ptr<Lsw5Simulator> simulator;
};

TEST_F(Lsw5SimulatorASanTest, SafeFieldAccess) {
    uint32_t received, sent, count;
    
    // Test safe access functions - should not cause ASan errors
    simulator->get_frames_received_safe(&received);
    simulator->get_frames_sent_safe(&sent);
    simulator->get_scenario_count_safe(&count);
    
    // Verify values are zero initially
    EXPECT_EQ(received, 0);
    EXPECT_EQ(sent, 0);
    EXPECT_EQ(count, 0);
    
    // Add some data through public interface
    std::vector<uint8_t> request = {0x01, 0x02, 0x03};
    std::vector<uint8_t> response = {0x04, 0x05, 0x06};
    simulator->add_scenario("test", request, response);
    
    // Test safe access again
    simulator->get_frames_received_safe(&received);
    simulator->get_frames_sent_safe(&sent);
    simulator->get_scenario_count_safe(&count);
    
    EXPECT_EQ(received, 0);
    EXPECT_EQ(sent, 0);
    EXPECT_EQ(count, 1);
}

TEST_F(Lsw5SimulatorASanTest, FrameHandlingThroughPublicInterface) {
    // Test public interface that should trigger private methods safely
    std::vector<uint8_t> frame = {0x01, 0x02, 0x03, 0x04};
    
    // Add scenario that will send frames
    std::vector<uint8_t> request = {0x01, 0x02, 0x03};
    std::vector<uint8_t> response = {0x04, 0x05, 0x06};
    simulator->add_scenario("frame_test", request, response);
    
    // Run scenario - this should increment frames_sent safely
    simulator->run_scenario("frame_test");
    
    // Verify frame was sent through safe access
    uint32_t sent;
    simulator->get_frames_sent_safe(&sent);
    EXPECT_EQ(sent, 1);
    
    // Test scenario count
    uint32_t count;
    simulator->get_scenario_count_safe(&count);
    EXPECT_EQ(count, 1);
}

TEST_F(Lsw5SimulatorASanTest, LargeDataHandling) {
    // Test with larger frames to stress test memory safety
    std::vector<uint8_t> large_frame(1024, 0xAA);
    
    // Add large scenario
    std::vector<uint8_t> large_request(2048, 0xBB);
    std::vector<uint8_t> large_response(2048, 0xCC);
    
    // Should not cause ASan errors
    EXPECT_NO_THROW({
        simulator->add_scenario("large_scenario", large_request, large_response);
    });
    
    // Test scenario count
    uint32_t count;
    simulator->get_scenario_count_safe(&count);
    EXPECT_EQ(count, 1);
    
    // Run scenario
    simulator->run_scenario("large_scenario");
    
    uint32_t sent;
    simulator->get_frames_sent_safe(&sent);
    EXPECT_EQ(sent, 1);
}

TEST_F(Lsw5SimulatorASanTest, EdgeCases) {
    // Test nullptr handling in safe functions
    simulator->get_frames_received_safe(nullptr);
    simulator->get_frames_sent_safe(nullptr);
    simulator->get_scenario_count_safe(nullptr);
    
    // Test with maximum size scenario name
    std::string long_name(100, 'A');
    std::vector<uint8_t> request = {0x01};
    std::vector<uint8_t> response = {0x02};
    
    // Should not throw
    EXPECT_NO_THROW({
        simulator->add_scenario(long_name, request, response);
    });
    
    // Test with empty scenario name - should throw
    EXPECT_THROW({
        simulator->add_scenario("", request, response);
    }, std::invalid_argument);
    
    // Test with very large frame - should throw
    std::vector<uint8_t> huge_frame(70000, 0xFF);
    EXPECT_THROW({
        simulator->add_scenario("huge", huge_frame, huge_frame);
    }, std::invalid_argument);
}

TEST_F(Lsw5SimulatorASanTest, MemorySafetyThroughMemcpy) {
    uint32_t test_values[3];
    
    // Test that memcpy works correctly for different sizes
    simulator->get_frames_received_safe(&test_values[0]);
    simulator->get_frames_sent_safe(&test_values[1]);
    simulator->get_scenario_count_safe(&test_values[2]);
    
    // All should be zero initially
    EXPECT_EQ(test_values[0], 0);
    EXPECT_EQ(test_values[1], 0);
    EXPECT_EQ(test_values[2], 0);
    
    // Add and run scenario
    std::vector<uint8_t> request = {0x01, 0x02, 0x03};
    std::vector<uint8_t> response = {0x04, 0x05, 0x06};
    simulator->add_scenario("memcpy_test", request, response);
    simulator->run_scenario("memcpy_test");
    
    // Test again with memcpy
    simulator->get_frames_received_safe(&test_values[0]);
    simulator->get_frames_sent_safe(&test_values[1]);
    simulator->get_scenario_count_safe(&test_values[2]);
    
    EXPECT_EQ(test_values[0], 0);  // run_scenario doesn't increment received
    EXPECT_EQ(test_values[1], 1);
    EXPECT_EQ(test_values[2], 1);
}

TEST_F(Lsw5SimulatorASanTest, OverflowProtection) {
    // Add multiple scenarios to test safe counting
    for (int i = 0; i < 10; i++) {
        std::string name = "scenario_" + std::to_string(i);
        std::vector<uint8_t> request = {0x01};
        std::vector<uint8_t> response = {0x02};
        simulator->add_scenario(name, request, response);
    }
    
    // Run all scenarios
    for (int i = 0; i < 10; i++) {
        std::string name = "scenario_" + std::to_string(i);
        simulator->run_scenario(name);
    }
    
    // Should not overflow
    uint32_t sent;
    simulator->get_frames_sent_safe(&sent);
    EXPECT_EQ(sent, 10);
    
    uint32_t count;
    simulator->get_scenario_count_safe(&count);
    EXPECT_EQ(count, 10);
}

TEST_F(Lsw5SimulatorASanTest, DefaultScenarios) {
    // Load default scenarios
    simulator->load_default_scenarios();
    
    uint32_t count;
    simulator->get_scenario_count_safe(&count);
    EXPECT_GT(count, 0);
    
    auto scenarios = simulator->get_scenarios();
    EXPECT_GT(scenarios.size(), 0);
}

TEST_F(Lsw5SimulatorASanTest, DeviceIdAndCallbacks) {
    // Test device ID setting
    simulator->set_device_id("test-device-123");

    // Add and run scenario - callback test done in separate test
    std::vector<uint8_t> request = {0x01, 0x02, 0x03};
    std::vector<uint8_t> response = {0x04, 0x05, 0x06};
    simulator->add_scenario("callback_test", request, response);
    simulator->run_scenario("callback_test");

    // Verify scenario was processed
    uint32_t sent;
    simulator->get_frames_sent_safe(&sent);
    EXPECT_EQ(sent, 1);
}