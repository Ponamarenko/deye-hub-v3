idf_component_register(
    SRCS
        "scheduler/scheduler.cpp"
        "scheduler/request.cpp"
        "wifi_provisioning.cpp"
        "store/store.cpp"
        "store/store_snapshot.cpp"
        "link/link_fsm.cpp"
        "link/logger_identity.cpp"
        "link/retry_policy.cpp"
        "link/transport_budget.cpp"
        "link/rescan_policy.cpp"
        "link/link_factory.cpp"
        "link/solarman_v5_link.cpp"
        "transport/transport_factory.cpp"
        "transport/tcp_transport.cpp"
        "protocol/v5.cpp"
        "modbus/modbus.cpp"
        "ota_verifier.cpp"
    INCLUDE_DIRS "." "modbus" "transport"
    REQUIRES mbedtls
)

target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
target_compile_options(${COMPONENT_LIB} PRIVATE
    -Wall -Wextra -Werror
    -fno-exceptions -fno-rtti
)
