idf_component_register(
    SRCS "main.cpp"
    INCLUDE_DIRS "."
    REQUIRES deye_core deye_web deye_config deye_hal esp_app_format esp_netif esp_event esp_wifi esp_driver_rmt app_update
)

target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_17)
