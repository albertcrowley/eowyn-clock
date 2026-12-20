cmake_minimum_required(VERSION 3.16)
set(IDF_TARGET esp32p4 CACHE STRING "Target chip")
option(CLOCK_USE_LOCAL_WIFI_DEPS "Use downloaded Wi-Fi components without registry access" OFF)
if(CLOCK_USE_LOCAL_WIFI_DEPS)
    list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/managed_components/espressif__cmake_utilities")
    set(EXTRA_COMPONENT_DIRS
        "${CMAKE_CURRENT_LIST_DIR}/.tools/network-deps/esp_hosted-2.12.3/esp_hosted"
        "${CMAKE_CURRENT_LIST_DIR}/.tools/network-deps/esp_wifi_remote-0.16.1/esp_wifi_remote"
        "${CMAKE_CURRENT_LIST_DIR}/managed_components/lvgl__lvgl"
        "${CMAKE_CURRENT_LIST_DIR}/managed_components/espressif__esp_lcd_ek79007"
        "${CMAKE_CURRENT_LIST_DIR}/managed_components/espressif__cmake_utilities")
endif()
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
set(COMPONENTS main)
project(eowyn_clock)
