# ECHOSCAPE Constellation - desktop build (CLAP + VST3)
#
#   cmake -S desktop -B build -DCMAKE_BUILD_TYPE=Release
#   cmake --build build --config Release
#
# The CLAP SDK, clap-wrapper and the VST3 SDK (all MIT) are downloaded at configure time.
# To build offline, pass -DCLAP_WRAPPER_ROOT=... -DCLAP_SDK_ROOT=... -DVST3_SDK_ROOT=...
cmake_minimum_required(VERSION 3.21)

set(CMAKE_OSX_DEPLOYMENT_TARGET 10.13 CACHE STRING "")
project(echoscape-constellation VERSION 1.1.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(PRODUCT_NAME "Constellation")
set(PRODUCT_VENDOR "ECHOSCAPE")
set(PLUGIN_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../mpc")

# --- SDKs ----------------------------------------------------------------------------------------
include(FetchContent)
if (POLICY CMP0169)
    cmake_policy(SET CMP0169 OLD)   # FetchContent_Populate: clap-wrapper is added below, excluded from "all"
endif()
if (NOT CLAP_WRAPPER_ROOT)
    FetchContent_Declare(clap-wrapper
        GIT_REPOSITORY https://github.com/free-audio/clap-wrapper.git
        GIT_TAG c3a2531a5e66572b4246fc64271e2103d0de37bb
        GIT_SHALLOW FALSE)
    FetchContent_GetProperties(clap-wrapper)
    if (NOT clap-wrapper_POPULATED)
        FetchContent_Populate(clap-wrapper)
    endif()
    set(CLAP_WRAPPER_ROOT ${clap-wrapper_SOURCE_DIR})
endif()
if (NOT CLAP_SDK_ROOT OR NOT VST3_SDK_ROOT)
    set(CLAP_WRAPPER_DOWNLOAD_DEPENDENCIES TRUE CACHE BOOL "" FORCE)
endif()
add_subdirectory(${CLAP_WRAPPER_ROOT} clap-wrapper EXCLUDE_FROM_ALL)

# --- the plugin: MPC source + desktop bridge ------------------------------------------------------
add_library(constellation-impl STATIC
    ${PLUGIN_DIR}/src/Constellation.cpp
    bridge/clap_bridge.cpp)
target_include_directories(constellation-impl PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/framework
    ${CMAKE_CURRENT_SOURCE_DIR}/bridge
    ${PLUGIN_DIR}/src)
set(ECHO_CLAP_ID "com.echoscape.constellation")
set(ECHO_URL "https://www.thumpermusic.us/")
set(ECHO_DESCRIPTION "One-shot randomiser: eight slots of sorted one-shots that stay in key")
set(ECHO_IS_INSTRUMENT 1)
set(ECHO_FEATURES "instrument,sampler,synthesizer,stereo")
set(ECHO_CONTENT_DIRS "")
foreach(cat Bass Lead Pluck Pad Keys Bell Chord Arp Brass Strings Guitar Vocal Synth FX Other)
    string(APPEND ECHO_CONTENT_DIRS "Content/Samples/${cat},")
endforeach()
configure_file(bridge/echo_config.h.in ${CMAKE_CURRENT_BINARY_DIR}/generated/echo_config.h @ONLY)
target_include_directories(constellation-impl PUBLIC ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_compile_definitions(constellation-impl PUBLIC MPC_DESKTOP=1)
target_link_libraries(constellation-impl PUBLIC clap)
if (WIN32)
    target_link_libraries(constellation-impl PUBLIC shell32 ole32)
endif()
if (MINGW)
    target_link_options(constellation-impl PUBLIC -static -static-libgcc -static-libstdc++)
elseif (UNIX AND NOT APPLE)
    # carry the C++ runtime inside the plugin so it loads on older distros too
    target_link_options(constellation-impl PUBLIC -static-libgcc -static-libstdc++)
endif()
if (MSVC)
    target_compile_options(constellation-impl PRIVATE /utf-8 /W3)
    target_compile_definitions(constellation-impl PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)
else()
    target_compile_options(constellation-impl PRIVATE -O2 -Wall -Wno-unused-parameter)
endif()

if (APPLE)
    set(ECHO_FORMATS CLAP VST3)
else()
    set(ECHO_FORMATS CLAP VST3)
endif()

make_clapfirst_plugins(
    TARGET_NAME constellation
    IMPL_TARGET constellation-impl
    OUTPUT_NAME "${PRODUCT_NAME}"
    ENTRY_SOURCE bridge/clap_entry.cpp
    BUNDLE_IDENTIFIER "com.echoscape.constellation"
    BUNDLE_VERSION ${PROJECT_VERSION}
    COPY_AFTER_BUILD FALSE
    WINDOWS_FOLDER_VST3 TRUE
    PLUGIN_FORMATS ${ECHO_FORMATS}
    ASSET_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/out)

# --- test host (Linux/macOS): loads the .clap, plays notes, checks pitch, state and params -------
if (NOT WIN32)
    add_executable(clap-host-test tests/clap_host_test.cpp)
    target_link_libraries(clap-host-test PRIVATE clap ${CMAKE_DL_LIBS})
endif()

# MinGW adds a "lib" prefix to shared modules; VST3 bundles must hold <Name>.vst3 exactly.
foreach(t constellation_vst3 constellation_clap)
    if (TARGET ${t})
        set_target_properties(${t} PROPERTIES PREFIX "")
    endif()
endforeach()
