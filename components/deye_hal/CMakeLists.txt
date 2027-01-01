# deye_hal — Hardware Abstraction Layer for ESP-IDF (ESP-IDF only).
# Platform-specific implementations (NVS, network, time, logging).
idf_component_register(
    SRCS "hal_placeholder.cpp"
         "nvs_config_store.cpp"
         "network/tcp_socket.cpp"
         "network/wifi_manager.cpp"
         "led_controller.cpp"
    INCLUDE_DIRS "." "network"
    REQUIRES nvs_flash deye_config lwip deye_core esp_wifi esp_netif esp_event esp_timer esp_driver_gpio espressif__led_strip
)

target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
target_compile_options(${COMPONENT_LIB} PRIVATE
    -Wall -Wextra -Werror
    -fno-exceptions -fno-rtti
)
