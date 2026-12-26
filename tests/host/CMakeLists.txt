cmake_minimum_required(VERSION 3.16)

project(deye_hub_v3_host_tests)

# Enable testing
enable_testing()

# Add Google Test
find_package(GTest REQUIRED)

# Include directories
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/../../components/deye_core/link
    ${CMAKE_CURRENT_SOURCE_DIR}/../../components/deye_core/store
    ${CMAKE_CURRENT_SOURCE_DIR}/../../components/deye_core/scheduler
    ${CMAKE_CURRENT_SOURCE_DIR}/../../components/deye_core/transport
    ${CMAKE_CURRENT_SOURCE_DIR}/../../sim
)

# Test executables
add_executable(test_link_fsm test_link_fsm.cpp)
target_link_libraries(test_link_fsm GTest::GTest GTest::Main)

add_executable(test_store test_store.cpp)
target_link_libraries(test_store GTest::GTest GTest::Main)

add_executable(test_scheduler test_scheduler.cpp)
target_link_libraries(test_scheduler GTest::GTest GTest::Main)

add_executable(test_transport test_transport.cpp)
target_link_libraries(test_transport GTest::GTest GTest::Main)

add_executable(test_lsw5_simulator test_lsw5_simulator.cpp)
target_link_libraries(test_lsw5_simulator GTest::GTest GTest::Main)

# Add tests
add_test(NAME LinkFSM COMMAND test_link_fsm)
add_test(NAME Store COMMAND test_store)
add_test(NAME Scheduler COMMAND test_scheduler)
add_test(NAME Transport COMMAND test_transport)
add_test(NAME Lsw5Simulator COMMAND test_lsw5_simulator)

# Test runner script
add_custom_command(
    OUTPUT test_results.txt
    COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure > test_results.txt
    DEPENDS test_link_fsm test_store test_scheduler test_transport test_lsw5_simulator
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)

add_custom_target(run_tests ALL
    COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure
    DEPENDS test_link_fsm test_store test_scheduler test_transport test_lsw5_simulator
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)