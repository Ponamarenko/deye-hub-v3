# Configuration store component (adapted from v1.7.x deye_config).
# Pure C++17, no ESP-IDF headers, no hardcoded credentials.
idf_component_register(
    SRCS "config.cpp"
    INCLUDE_DIRS "."
)
