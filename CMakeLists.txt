cmake_minimum_required(VERSION 3.21.0)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if ("${CMAKE_SYSTEM_NAME}" STREQUAL "iOS" OR IOS)
    set(CMAKE_OSX_ARCHITECTURES "arm64")
else()
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64")
endif()
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

project(GDLevelImporter VERSION 1.0.0)

include(FetchContent)
FetchContent_Declare(
    gmd_api_source
    GIT_REPOSITORY https://github.com/ssidodkdkidjd-bot/GMD-API.git
    GIT_TAG be99ad3c5c590a7fc37ab9c8e7c1f1a28f2ecbd1
)
FetchContent_GetProperties(gmd_api_source)
if (NOT gmd_api_source_POPULATED)
    FetchContent_Populate(gmd_api_source)
endif()

file(GLOB_RECURSE SOURCES
    src/*.cpp
)

# Compile the import API implementation into this mod. This keeps importing
# self-contained and avoids requiring a separately installed runtime mod.
list(APPEND SOURCES
    ${gmd_api_source_SOURCE_DIR}/src/GMD.cpp
    ${gmd_api_source_SOURCE_DIR}/src/Lists.cpp
    ${gmd_api_source_SOURCE_DIR}/src/Shared.cpp
)

add_library(${PROJECT_NAME} SHARED ${SOURCES})
target_include_directories(${PROJECT_NAME} PRIVATE ${gmd_api_source_SOURCE_DIR}/include)

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "Unable to find Geode SDK! Please define GEODE_SDK environment variable to point to Geode")
else()
    message(STATUS "Found Geode: $ENV{GEODE_SDK}")
endif()

add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)

target_link_libraries(${PROJECT_NAME} geode-sdk)
setup_geode_mod(${PROJECT_NAME} EXTERNALS geode.node-ids:1.24.0)
