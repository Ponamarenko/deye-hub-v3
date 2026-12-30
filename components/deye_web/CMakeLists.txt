# Web UI component — lightweight HTTP server + WebSocket for Deye Hub v3.
# UI assets (HTML/CSS/JS) are embedded into the firmware binary via EMBED_FILES.
idf_component_register(
    SRCS "web_server.cpp"
         "session.cpp"
    INCLUDE_DIRS "."
    REQUIRES deye_core deye_config deye_hal
    PRIV_REQUIRES esp_http_server esp_timer esp_app_format esp_wifi esp_system esp_event
    EMBED_FILES "data/www/index.html" "data/www/style.css" "data/www/app.js"
)

target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
target_compile_options(${COMPONENT_LIB} PRIVATE
    -Wall -Wextra -Werror
    -fno-exceptions -fno-rtti
)
