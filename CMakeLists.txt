cmake_minimum_required(VERSION 3.25)

project(baccan-drums
    VERSION 0.1.0
    DESCRIPTION "Baccan 16-Pad Drum Machine & Sampler (First-Party Baccan Audio Plugin)"
    HOMEPAGE_URL "https://github.com/baccan-audio/baccan-drums"
    LANGUAGES CXX)

add_library(baccan_drums_headers INTERFACE)
target_include_directories(baccan_drums_headers INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
add_library(baccan::drums_headers ALIAS baccan_drums_headers)

if(TARGET baccan_audio AND TARGET baccan::clap_headers)
    add_library(baccan_drums_clap MODULE
        src/baccan_drums_clap.cpp)
    target_include_directories(baccan_drums_clap PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_SOURCE_DIR}/src")
    target_compile_options(baccan_drums_clap PRIVATE -fno-exceptions -fno-rtti)
    target_link_libraries(baccan_drums_clap PRIVATE baccan::clap_headers baccan::warnings)
    set_target_properties(baccan_drums_clap PROPERTIES
        PREFIX ""
        OUTPUT_NAME "baccan-drums"
        SUFFIX ".clap"
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins")
endif()
