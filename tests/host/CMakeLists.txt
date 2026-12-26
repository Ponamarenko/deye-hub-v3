cmake_minimum_required(VERSION 3.16)

project(deye_hub_v3_host_tests)

# Enable testing
enable_testing()

# Add Google Test
find_package(GTest REQUIRED)
include_directories(${GTest_INCLUDE_DIRS})

# Add source files for components
set(LINK_SOURCES
    ../../components/deye_core/link/link_fsm.cpp
    ../../components/deye_core/link/retry_policy.cpp
    ../../components/deye_core/link/transport_budget.cpp
    ../../components/deye_core/link/logger_identity.cpp
    ../../components/deye_core/link/rescan_policy.cpp
    ../../components/deye_core/link/link_factory.cpp
)

set(STORE_SOURCES
    ../../components/deye_core/store/store.cpp
    ../../components/deye_core/store/store_snapshot.cpp
)

set(SCHEDULER_SOURCES
    ../../components/deye_core/scheduler/scheduler.cpp
    ../../components/deye_core/scheduler/request.cpp
)

add_executable(test_scheduler_det test_scheduler_det.cpp ${SCHEDULER_SOURCES})
target_link_libraries(test_scheduler_det gtest gtest_main)

# Include directories
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/../../components/deye_core/link
    ${CMAKE_CURRENT_SOURCE_DIR}/../../components/deye_core/store
    ${CMAKE_CURRENT_SOURCE_DIR}/../../components/deye_core/scheduler
    ${CMAKE_CURRENT_SOURCE_DIR}/../../components/deye_core/transport
    ${CMAKE_CURRENT_SOURCE_DIR}/../../sim
)

# Test executables
add_executable(test_link_fsm test_link_fsm.cpp ${LINK_SOURCES})
target_link_libraries(test_link_fsm gtest gtest_main)

add_executable(test_link_factory test_link_factory.cpp ${LINK_SOURCES})
target_link_libraries(test_link_factory gtest gtest_main)

add_executable(test_store test_store.cpp ${STORE_SOURCES})
target_link_libraries(test_store gtest gtest_main)

add_executable(test_scheduler test_scheduler.cpp ${SCHEDULER_SOURCES})
target_link_libraries(test_scheduler gtest gtest_main)

set(TRANSPORT_SOURCES
    ../../components/deye_core/transport/transport_factory.cpp
)

add_executable(test_transport test_transport.cpp ${TRANSPORT_SOURCES})
target_link_libraries(test_transport gtest gtest_main)

set(SIM_SOURCES
    ../../sim/lsw5_simulator.cpp
)

add_executable(test_lsw5_simulator test_lsw5_simulator.cpp ${SIM_SOURCES})
target_link_libraries(test_lsw5_simulator gtest gtest_main)

add_executable(test_lsw5_simulator_asan test_lsw5_simulator_asan.cpp ${SIM_SOURCES})
target_link_libraries(test_lsw5_simulator_asan gtest gtest_main)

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

# Ensure test executables are built
add_custom_target(build_tests ALL
    DEPENDS test_link_fsm test_store test_scheduler test_transport test_lsw5_simulator
)