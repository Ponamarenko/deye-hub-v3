# ESP-IDF project entry point.
# Host tests use tests/host/CMakeLists.txt directly (not this file).
cmake_minimum_required(VERSION 3.16)

set(EXTRA_COMPONENT_DIRS ${CMAKE_CURRENT_LIST_DIR}/components)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(deye_hub_v3)
