cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD_HEADER_DIRS ${CMAKE_CURRENT_LIST_DIR}/boards)
set(PICO_BOARD waveshare_rp2350_touch_lcd_3.49 CACHE STRING "Board type")

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

# Raspberry Pi Pico SDK location (override with -DPICO_SDK_PATH=... )
if(NOT DEFINED PICO_SDK_PATH)
  if(DEFINED ENV{PICO_SDK_PATH})
    set(PICO_SDK_PATH $ENV{PICO_SDK_PATH})
  else()
    set(PICO_SDK_PATH ${CMAKE_CURRENT_LIST_DIR}/../pico/pico-sdk)
  endif()
endif()
include(pico_sdk_import.cmake)

if (PICO_SDK_VERSION_STRING VERSION_LESS "1.4.0")
  message(FATAL_ERROR "Raspberry Pi Pico SDK version 1.4.0 (or later) required. Your version is ${PICO_SDK_VERSION_STRING}")
endif()

project(HomeworkTimer-RP2350 C CXX ASM)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# ---------- LVGL 9.3 (lib/lvgl) ----------
set(LVGL_DIR ${CMAKE_CURRENT_LIST_DIR}/lib/lvgl)
set(LV_BUILD_CONF_PATH ${CMAKE_CURRENT_LIST_DIR}/app/lv_conf.h CACHE PATH "LVGL configuration")
set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "Build LVGL demos")
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "Build LVGL examples")
set(CONFIG_LV_USE_THORVG_INTERNAL OFF CACHE BOOL "Build ThorVG")
add_subdirectory(${LVGL_DIR})
target_include_directories(lvgl PUBLIC ${LVGL_DIR})

# ---------- Waveshare board libraries ----------
add_subdirectory(./lib/Config)
add_subdirectory(./lib/QSPI_PIO)
add_subdirectory(./lib/LCD)
add_subdirectory(./lib/Touch)

# ---------- Application ----------
file(GLOB APP_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/app/*.c)
file(GLOB APP_ASSET_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/app/assets/*.c)
list(FILTER APP_ASSET_SOURCES EXCLUDE REGEX "ui_icon_(weather_.*|menu_wifi)\\.c$")

add_executable(${PROJECT_NAME} main.c ${APP_SOURCES} ${APP_ASSET_SOURCES})

pico_generate_pio_header(QSPI_PIO ${CMAKE_CURRENT_LIST_DIR}/lib/QSPI_PIO/qspi.pio)
pico_generate_pio_header(${PROJECT_NAME} ${CMAKE_CURRENT_LIST_DIR}/app/alarm_i2s.pio)
target_include_directories(QSPI_PIO PUBLIC ${CMAKE_CURRENT_BINARY_DIR})

pico_set_program_name(${PROJECT_NAME} "HomeworkTimer-RP2350")
pico_set_program_version(${PROJECT_NAME} "1.0")

pico_enable_stdio_uart(${PROJECT_NAME} 0)
pico_enable_stdio_usb(${PROJECT_NAME} 1)

target_link_libraries(${PROJECT_NAME} PRIVATE
    lvgl
    Config
    QSPI_PIO
    LCD
    Touch
    pico_stdlib
    hardware_spi
    hardware_i2c
    hardware_gpio
    hardware_adc
    hardware_pwm
    hardware_dma
    hardware_pio
    pico_multicore
)

target_include_directories(${PROJECT_NAME} PRIVATE
  ${CMAKE_CURRENT_LIST_DIR}
  ${CMAKE_CURRENT_LIST_DIR}/app
  ${CMAKE_CURRENT_LIST_DIR}/lib/Config
  ${CMAKE_CURRENT_LIST_DIR}/lib/QSPI_PIO
  ${CMAKE_CURRENT_LIST_DIR}/lib/LCD
  ${CMAKE_CURRENT_LIST_DIR}/lib/Touch
)

set_source_files_properties(${APP_SOURCES} PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra")

pico_add_extra_outputs(${PROJECT_NAME})
