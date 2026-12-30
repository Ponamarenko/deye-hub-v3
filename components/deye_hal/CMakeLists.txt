# deye_hal — Hardware Abstraction Layer for ESP-IDF (ESP-IDF only).
# Platform-specific implementations (NVS, network, time, logging).
idf_component_register(
    SRCS "hal_placeholder.cpp"
         "nvs_config_store.cpp"
    INCLUDE_DIRS "."
    REQUIRES nvs_flash deye_config
)

target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
target_compile_options(${COMPONENT_LIB} PRIVATE
    -Wall -Wextra -Werror
    -fno-exceptions -fno-rtti
)
