cmake_minimum_required(VERSION 3.16)

# Minimal emergency firmware project - includes only necessary components
# This is built separately from the main firmware

set(EXTRA_COMPONENT_DIRS
    "/project/components/deye_config"
    "/project/components/deye_hal"
    "/project/components/deye_web"
)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

project(deye_hub_v3_emergency)