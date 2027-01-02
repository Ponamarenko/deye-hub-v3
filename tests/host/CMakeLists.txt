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
    ../../components/deye_core/link/rescan_policy.cpp
    ../../components/deye_core/link/link_factory.cpp
    ../../components/deye_core/link/solarman_v5_link.cpp
    ../../components/deye_core/protocol/v5.cpp
)

set(STORE_SOURCES
    ../../components/deye_core/store/store.cpp
    ../../components/deye_core/store/store_snapshot.cpp
)

set(CONFIG_SOURCES
    ../../components/deye_config/config.cpp
)

# Mock ESP-IDF / FreeRTOS for host testing of ESP-IDF-dependent components.
set(MOCK_SOURCES
    mocks/mocks.cpp
)
include_directories(mocks)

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
    ${CMAKE_CURRENT_SOURCE_DIR}/../../components/deye_core/protocol
    ${CMAKE_CURRENT_SOURCE_DIR}/../../components/deye_config
    ${CMAKE_CURRENT_SOURCE_DIR}/../../sim
    ${CMAKE_CURRENT_SOURCE_DIR}/../../components/deye_core/transport
    ${CMAKE_CURRENT_SOURCE_DIR}/mocks
)

# Test executables
add_executable(test_link_fsm test_link_fsm.cpp ${LINK_SOURCES})
target_link_libraries(test_link_fsm gtest gtest_main)

add_executable(test_link_factory test_link_factory.cpp ${LINK_SOURCES})
target_link_libraries(test_link_factory gtest gtest_main)

add_executable(test_store test_store.cpp ${STORE_SOURCES})
target_link_libraries(test_store gtest gtest_main)

add_executable(test_config test_config.cpp ${CONFIG_SOURCES})
target_link_libraries(test_config gtest gtest_main)

add_executable(test_session test_session.cpp mocks/mocks.cpp ../../components/deye_web/session.cpp)
target_link_libraries(test_session gtest gtest_main)
target_include_directories(test_session PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../components/deye_web)

add_executable(test_wifi_provisioning test_rollback_decision test_rollback_decision test_wifi_provisioning test_rollback_decision test_rollback_decision.cpp
    ../../components/deye_core/wifi_provisioning.cpp)

add_executable(test_rollback_decision test_rollback_decision.cpp
    ../../components/deye_core/rollback_decision.cpp)
target_include_directories(test_rollback_decision PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../components/deye_core)
target_link_libraries(test_rollback_decision gtest gtest_main)
target_include_directories(test_wifi_provisioning test_rollback_decision test_rollback_decision PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../components/deye_core)
target_link_libraries(test_wifi_provisioning test_rollback_decision test_rollback_decision gtest gtest_main)

add_executable(test_scheduler test_scheduler.cpp ${SCHEDULER_SOURCES})
target_link_libraries(test_scheduler gtest gtest_main)

set(TRANSPORT_SOURCES
    ../../components/deye_core/transport/transport_factory.cpp
    ../../components/deye_core/transport/tcp_transport.cpp
)

add_executable(test_transport test_transport.cpp ${TRANSPORT_SOURCES})
target_link_libraries(test_transport gtest gtest_main)

add_executable(test_tcp_transport test_tcp_transport.cpp ${TRANSPORT_SOURCES})
target_link_libraries(test_tcp_transport gtest gtest_main)
target_compile_options(test_tcp_transport PRIVATE -fno-exceptions -fno-rtti -Wall -Wextra -Werror)

set(SIM_SOURCES
    ../../sim/lsw5_simulator.cpp
    ../../components/deye_core/protocol/v5.cpp
)

add_executable(test_lsw5_simulator test_lsw5_simulator.cpp ${SIM_SOURCES})
target_link_libraries(test_lsw5_simulator gtest gtest_main)

add_executable(test_lsw5_simulator_asan test_lsw5_simulator_asan.cpp ${SIM_SOURCES})
target_link_libraries(test_lsw5_simulator_asan gtest gtest_main)

# Missing component tests
set(LINK_EXTRA_SOURCES
    ../../components/deye_core/link/retry_policy.cpp
    ../../components/deye_core/link/transport_budget.cpp
    ../../components/deye_core/link/link_fsm.cpp
)

add_executable(test_retry test_retry.cpp ${LINK_EXTRA_SOURCES})
target_link_libraries(test_retry gtest gtest_main)

add_executable(test_budget test_budget.cpp ${LINK_EXTRA_SOURCES})
target_link_libraries(test_budget gtest gtest_main)

# Store register map test
add_executable(test_register_map test_register_map.cpp ${STORE_SOURCES})
target_link_libraries(test_register_map gtest gtest_main)
target_compile_definitions(test_register_map PRIVATE "DEYE_REPO_ROOT=${CMAKE_CURRENT_SOURCE_DIR}/../..")

# V5 frames test (uses protocol + simulator)
set(V5_FRAMES_SOURCES
    ../../sim/lsw5_simulator.cpp
    ../../components/deye_core/protocol/v5.cpp
)

add_executable(test_v5_frames test_v5_frames.cpp ${V5_FRAMES_SOURCES} ${LINK_EXTRA_SOURCES})
target_link_libraries(test_v5_frames gtest gtest_main)

# Survey test (uses store, link factory and SolarmanV5Link)
add_executable(test_survey test_survey.cpp ${STORE_SOURCES} ${LINK_SOURCES})
target_link_libraries(test_survey gtest gtest_main)

# Add tests
add_test(NAME LinkFSM COMMAND test_link_fsm)
add_test(NAME LinkFactory COMMAND test_link_factory)
add_test(NAME Store COMMAND test_store)
add_test(NAME Scheduler COMMAND test_scheduler)
add_test(NAME SchedulerDeterministic COMMAND test_scheduler_det)
add_test(NAME Transport COMMAND test_transport)
add_test(NAME Lsw5Simulator COMMAND test_lsw5_simulator)
add_test(NAME Lsw5SimulatorASan COMMAND test_lsw5_simulator_asan)
add_test(NAME Retry COMMAND test_retry)
add_test(NAME Budget COMMAND test_budget)
add_test(NAME RegisterMap COMMAND test_register_map)
add_test(NAME V5Frames COMMAND test_v5_frames)
add_test(NAME Survey COMMAND test_survey)
add_test(NAME Config COMMAND test_config)
add_test(NAME TcpTransport COMMAND test_tcp_transport)
add_test(NAME Session COMMAND test_session)
add_test(NAME WifiProvisioning COMMAND test_wifi_provisioning test_rollback_decision test_rollback_decision)
add_test(NAME RollbackDecision COMMAND test_rollback_decision)

# Test runner script
add_custom_command(
    OUTPUT test_results.txt
    COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure > test_results.txt
    DEPENDS test_link_fsm test_link_factory test_store test_config test_scheduler test_scheduler_det test_transport test_tcp_transport test_lsw5_simulator test_lsw5_simulator_asan test_retry test_budget test_register_map test_v5_frames test_survey test_session test_wifi_provisioning test_rollback_decision test_rollback_decision
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)

add_custom_target(run_tests ALL
    COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure
    DEPENDS test_link_fsm test_link_factory test_store test_config test_scheduler test_scheduler_det test_transport test_tcp_transport test_lsw5_simulator test_lsw5_simulator_asan test_retry test_budget test_register_map test_v5_frames test_survey test_session test_wifi_provisioning test_rollback_decision test_rollback_decision
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)

# Ensure test executables are built
add_custom_target(build_tests ALL
    DEPENDS test_link_fsm test_link_factory test_store test_config test_scheduler test_scheduler_det test_transport test_tcp_transport test_lsw5_simulator test_lsw5_simulator_asan test_retry test_budget test_register_map test_v5_frames test_survey test_session test_wifi_provisioning test_rollback_decision test_rollback_decision
)
# Hardened flags for core and simulator translation units.
# GTest itself requires exceptions/RTTI, so flags are applied per source file.
set(HARDENED_CORE_FLAGS -fno-exceptions -fno-rtti -Wall -Wextra -Werror)
function(apply_hardened_core_flags target)
    get_target_property(target_sources ${target} SOURCES)
    foreach(src IN LISTS target_sources)
        if(src MATCHES "(components/deye_core|sim)/.*\\.(cpp|cc|cxx)$")
            set_source_files_properties(${src} PROPERTIES COMPILE_OPTIONS "${HARDENED_CORE_FLAGS}")
        endif()
    endforeach()
endfunction()

get_property(HOST_TEST_TARGETS DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
foreach(target IN LISTS HOST_TEST_TARGETS)
    if(TARGET ${target})
        apply_hardened_core_flags(${target})
    endif()
endforeach()
