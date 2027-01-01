idf_component_register(
    SRCS "main_emergency.cpp"
    INCLUDE_DIRS "."
    REQUIRES deye_config deye_hal deye_web esp_app_format esp_netif esp_event esp_wifi app_update
)

target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_17)