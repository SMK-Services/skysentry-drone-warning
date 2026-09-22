cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# shared ESP-IDF components live outside this project dir
set(EXTRA_COMPONENT_DIRS ${CMAKE_CURRENT_LIST_DIR}/../shared)

project(skysentry_acoustic)
