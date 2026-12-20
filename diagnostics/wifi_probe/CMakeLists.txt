cmake_minimum_required(VERSION 3.16)
set(IDF_TARGET esp32p4 CACHE STRING "Target chip")
set(EXTRA_COMPONENT_DIRS
    "${CMAKE_CURRENT_LIST_DIR}/../../.tools/network-deps/esp_hosted-2.12.3/esp_hosted"
    "${CMAKE_CURRENT_LIST_DIR}/../../.tools/network-deps/esp_wifi_remote-0.16.1/esp_wifi_remote")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
set(COMPONENTS main)
project(clock_wifi_probe)
