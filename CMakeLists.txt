cmake_minimum_required(VERSION 3.20)
project(G29DualSenseBridge LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(SDL2 CONFIG REQUIRED)

set(VIIPER_ROOT "" CACHE PATH "Folder containing libVIIPER.h and libVIIPER import/shared library")
find_path(VIIPER_INCLUDE_DIR libVIIPER.h
    HINTS "${VIIPER_ROOT}" "${VIIPER_ROOT}/include")
find_library(VIIPER_LIBRARY
    NAMES libVIIPER VIIPER
    HINTS "${VIIPER_ROOT}" "${VIIPER_ROOT}/lib" "${VIIPER_ROOT}/bin")

if(NOT VIIPER_INCLUDE_DIR OR NOT VIIPER_LIBRARY)
    message(FATAL_ERROR "Could not find libVIIPER.h and libVIIPER library. Set -DVIIPER_ROOT=... ")
endif()

add_executable(g29_dualsense_bridge main.cpp)
target_include_directories(g29_dualsense_bridge PRIVATE "${VIIPER_INCLUDE_DIR}")
target_link_libraries(g29_dualsense_bridge PRIVATE SDL2::SDL2 "${VIIPER_LIBRARY}")

if(WIN32)
    target_compile_definitions(g29_dualsense_bridge PRIVATE SDL_MAIN_HANDLED)
endif()
