cmake_minimum_required(VERSION 3.20)
project(EdgeSense-TestLab VERSION 2.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(EDGESENSE_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

include(FetchContent)
FetchContent_Declare(
  Catch2
  URL https://github.com/catchorg/Catch2/archive/refs/tags/v3.7.1.tar.gz
  URL_HASH SHA256=c991b247a1a0d7bb9c39aa35faf0fe9e19764213f28ffba3109388e62ee0269c
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(Catch2)

set(EDGESENSE_FIRMWARE_SOURCES
  firmware/src/sensor_manager.cpp
  firmware/src/telemetry_manager.cpp
  firmware/src/diagnostics_manager.cpp
  firmware/src/ota_validator.cpp
  firmware/src/watchdog_manager.cpp
  firmware/src/storage_manager.cpp
  firmware/src/device_controller.cpp
)

add_library(edgesense_firmware_core STATIC ${EDGESENSE_FIRMWARE_SOURCES})
target_include_directories(edgesense_firmware_core PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/firmware/include
  ${CMAKE_CURRENT_SOURCE_DIR}/hal/include
)

add_library(edgesense_simulators STATIC simulators/src/fake_peripherals.cpp)
target_include_directories(edgesense_simulators PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/simulators/include
  ${CMAKE_CURRENT_SOURCE_DIR}/hal/include
)

add_library(edgesense_fault_injection STATIC fault_injection/src/fault_scenario.cpp)
target_include_directories(edgesense_fault_injection PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/fault_injection/include
)
target_link_libraries(edgesense_fault_injection
  PUBLIC edgesense_firmware_core edgesense_simulators
)

function(edgesense_enable_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive-)
    if(EDGESENSE_WARNINGS_AS_ERRORS)
      target_compile_options(${target} PRIVATE /WX)
    endif()
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    if(EDGESENSE_WARNINGS_AS_ERRORS)
      target_compile_options(${target} PRIVATE -Werror)
    endif()
  endif()
endfunction()

edgesense_enable_warnings(edgesense_firmware_core)
edgesense_enable_warnings(edgesense_simulators)
edgesense_enable_warnings(edgesense_fault_injection)

add_executable(edgesense_tests
  tests/test_sensor_manager.cpp
  tests/test_integration.cpp
  tests/test_ota_watchdog.cpp
  tests/test_telemetry_faults.cpp
  tests/test_storage.cpp
)
target_link_libraries(edgesense_tests PRIVATE
  edgesense_firmware_core
  edgesense_simulators
  edgesense_fault_injection
  Catch2::Catch2WithMain
)
edgesense_enable_warnings(edgesense_tests)

add_executable(edgesense_scenarios tools/scenario_runner.cpp)
target_link_libraries(edgesense_scenarios PRIVATE edgesense_fault_injection)
edgesense_enable_warnings(edgesense_scenarios)

include(CTest)
include(Catch)
file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/test-results")
catch_discover_tests(edgesense_tests
  TEST_PREFIX "edgesense."
  REPORTER junit
  OUTPUT_DIR "${CMAKE_BINARY_DIR}/test-results"
  OUTPUT_SUFFIX ".xml"
)

find_package(Python3 COMPONENTS Interpreter REQUIRED)
add_test(
  NAME edgesense.report_tool_tests
  COMMAND ${Python3_EXECUTABLE} -m unittest discover -s ${CMAKE_CURRENT_SOURCE_DIR}/tests/python -v
)
