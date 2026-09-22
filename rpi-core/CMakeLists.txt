cmake_minimum_required(VERSION 3.16)
project(skysentry-rpi-core
        VERSION 0.1.0
        DESCRIPTION "SKYSENTRY passive drone early-warning fusion/triage core"
        LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Threads REQUIRED)
find_package(PkgConfig REQUIRED)

pkg_check_modules(MOSQUITTO REQUIRED IMPORTED_TARGET libmosquitto)
find_package(SQLite3 REQUIRED)

add_library(skysentry_core STATIC
  src/fusion_engine.cpp
  src/triage_engine.cpp
  src/alert_bus.cpp
  src/config.cpp
  src/logging.cpp
  src/ring_buffer.cpp
)

target_include_directories(skysentry_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(skysentry_core
  PUBLIC PkgConfig::MOSQUITTO SQLite::SQLite3 Threads::Threads)

add_executable(sky-core src/main.cpp)
target_link_libraries(sky-core PRIVATE skysentry_core)

enable_testing()
add_executable(sky-tests tests/test_fusion.cpp tests/test_bearing.cpp)
target_include_directories(sky-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(sky-tests PRIVATE skysentry_core)
add_test(NAME fusion COMMAND sky-tests)
