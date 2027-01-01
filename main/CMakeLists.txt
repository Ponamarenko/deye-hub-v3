# Build mode: MAIN (default) or EMERGENCY
if(NOT DEFINED DEYE_BUILD_MODE)
    set(DEYE_BUILD_MODE "MAIN" CACHE STRING "Build mode: MAIN or EMERGENCY")
endif()

if(DEYE_BUILD_MODE STREQUAL "EMERGENCY")
    # Emergency firmware: minimal components, no deye_core (no inverter polling)
    set(DEYE_REQUIRES deye_web deye_config deye_hal esp_app_format esp_netif esp_event esp_wifi app_update)
    set(DEYE_SRCS "main_emergency.cpp")
else()
    # Main firmware: full components
    set(DEYE_REQUIRES deye_core deye_web deye_config deye_hal esp_app_format esp_netif esp_event esp_wifi esp_driver_rmt app_update)
    set(DEYE_SRCS "main.cpp")
endif()

idf_component_register(
    SRCS ${DEYE_SRCS}
    INCLUDE_DIRS "."
    REQUIRES ${DEYE_REQUIRES}
)

target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_17)
