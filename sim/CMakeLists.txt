# ACS LCD simulator: builds the real UI sources from ../main against LVGL 8.4
# (from ../managed_components) for a desktop, with shims for the hardware.
cmake_minimum_required(VERSION 3.16)
project(acs_lcd_sim C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug)
endif()

option(SIM_SDL "Build the SDL2 window (headless screenshots work without it)" ON)
option(SIM_PERF_MONITOR "Show LVGL's FPS/CPU overlay" OFF)
option(SIM_ASAN "Build with AddressSanitizer" OFF)

get_filename_component(REPO_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(LVGL_DIR "${REPO_DIR}/managed_components/lvgl__lvgl")
set(FW_MAIN "${REPO_DIR}/main")

# ---- LVGL ---------------------------------------------------------------
file(GLOB_RECURSE LVGL_SOURCES CONFIGURE_DEPENDS "${LVGL_DIR}/src/*.c")
add_library(lvgl STATIC ${LVGL_SOURCES})
target_include_directories(lvgl PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}/config"   # sim lv_conf.h wraps the device one
  "${LVGL_DIR}"
  "${LVGL_DIR}/src")
target_compile_definitions(lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE)
if(SIM_PERF_MONITOR)
  target_compile_definitions(lvgl PUBLIC SIM_PERF_MONITOR=1)
endif()
target_compile_options(lvgl PRIVATE -w)

# ---- Firmware UI sources compiled unchanged -----------------------------
# Hardware-facing files (main.cpp, lvgl_port_v8.cpp, mempoolAPI.c,
# wifiFeatures.cpp, httpServer.cpp, lcdSettings.cpp) are replaced by src/stubs.
set(FW_SOURCES
  ${FW_MAIN}/UIScreens.cpp
  ${FW_MAIN}/UIHandler.cpp
  ${FW_MAIN}/UISharedAssets.cpp
  ${FW_MAIN}/UIThemes.cpp
  ${FW_MAIN}/homescreen.cpp
  ${FW_MAIN}/miningStatsScreen.cpp
  ${FW_MAIN}/activityScreen.cpp
  ${FW_MAIN}/btcStats.cpp
  ${FW_MAIN}/tutorialScreen.cpp
  ${FW_MAIN}/initialSetupScreen.cpp
  ${FW_MAIN}/modelPresets.cpp
  ${FW_MAIN}/BAP.cpp
  ${FW_MAIN}/NVS.cpp
  ${FW_MAIN}/Clock.cpp
  ${FW_MAIN}/Time.cpp
  ${FW_MAIN}/DateStrings.cpp
  ${FW_MAIN}/spiffsDriver.cpp
  ${FW_MAIN}/interExtraBold32.c
  ${FW_MAIN}/interExtraBold56.c
  ${FW_MAIN}/interExtraBold72.c
  ${FW_MAIN}/interExtraBold144.c
  "${FW_MAIN}/interMedium16_19px (1).c"
  ${FW_MAIN}/interMedium24.c
)
if(EXISTS ${FW_MAIN}/interMedium16.c)
  list(APPEND FW_SOURCES ${FW_MAIN}/interMedium16.c)
endif()

set(SIM_SOURCES
  src/sim_main.cpp
  src/sim_display.cpp
  src/fixture.cpp
  src/stubs/lvgl_port_sim.cpp
  src/stubs/mempool_sim.cpp
  src/stubs/platform_sim.cpp
  shims/src/arduino_shim.cpp
  shims/src/nvs_shim.cpp
  shims/src/spiffs_shim.cpp
  third_party/cjson/cJSON.c
)

add_executable(lcd-sim ${SIM_SOURCES} ${FW_SOURCES})
target_include_directories(lcd-sim PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/src"
  "${REPO_DIR}/include"
  "${CMAKE_CURRENT_SOURCE_DIR}/shims/include"
  "${CMAKE_CURRENT_SOURCE_DIR}/third_party/cjson")
target_compile_definitions(lcd-sim PRIVATE
  ARDUINO=10800
  ESP_PLATFORM_SIM=1
  "PSRAM_ATTR="
  "SIM_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}\""
  "SIM_DATA_DIR=\"${REPO_DIR}/data\"")
# include/TimeLib.h typedefs time_t unless libc defines __time_t_defined
# (glibc and newlib do). The macOS SDK uses _TIME_T instead, so the typedef
# collides with the system one. Tell TimeLib the system type already exists.
if(APPLE)
  target_compile_definitions(lcd-sim PRIVATE __time_t_defined=1)
endif()
# The firmware is written for GCC on Xtensa; keep host warnings from burying
# real errors. Sim-owned files still get -Wall.
include(CheckCXXCompilerFlag)
check_cxx_compiler_flag(-fpermissive SIM_HAS_FPERMISSIVE)
set(FW_FLAGS "-w")
if(SIM_HAS_FPERMISSIVE AND NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  list(APPEND FW_FLAGS "-fpermissive")
endif()
set_source_files_properties(${FW_SOURCES} PROPERTIES COMPILE_OPTIONS "${FW_FLAGS}")
set_source_files_properties(${SIM_SOURCES} PROPERTIES COMPILE_OPTIONS "-Wall")
set_source_files_properties(third_party/cjson/cJSON.c PROPERTIES COMPILE_OPTIONS "-w")

find_package(ZLIB REQUIRED)
target_link_libraries(lcd-sim PRIVATE lvgl ZLIB::ZLIB)

if(SIM_SDL)
  find_package(SDL2 QUIET)
  if(SDL2_FOUND)
    target_compile_definitions(lcd-sim PRIVATE SIM_HAVE_SDL=1)
    if(TARGET SDL2::SDL2)
      target_link_libraries(lcd-sim PRIVATE SDL2::SDL2)
    else()
      target_include_directories(lcd-sim PRIVATE ${SDL2_INCLUDE_DIRS})
      target_link_libraries(lcd-sim PRIVATE ${SDL2_LIBRARIES})
    endif()
    message(STATUS "lcd-sim: SDL2 window enabled")
  else()
    message(WARNING "lcd-sim: SDL2 not found; building headless only (brew install sdl2 / apt install libsdl2-dev)")
  endif()
endif()

if(SIM_ASAN)
  target_compile_options(lcd-sim PRIVATE -fsanitize=address -fno-omit-frame-pointer)
  target_link_options(lcd-sim PRIVATE -fsanitize=address)
endif()
