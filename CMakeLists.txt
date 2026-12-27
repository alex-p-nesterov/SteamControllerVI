cmake_minimum_required(VERSION 3.24)
project(SteamControllerVI VERSION 0.1.0 LANGUAGES C CXX)

option(SCVI_BUILD_PLUGIN "Build the VISE .asi plugin" ON)
option(SCVI_BUILD_TESTS "Build standalone controller mapping tests" ON)
set(VISE_SDK_INCLUDE_DIR "" CACHE PATH "Path to VISE SDK include directory")

if(SCVI_BUILD_PLUGIN)
    if(NOT EXISTS "${VISE_SDK_INCLUDE_DIR}/vise.h")
        message(FATAL_ERROR
            "VISE SDK header not found. Configure with -DVISE_SDK_INCLUDE_DIR=<sdk>/include")
    endif()
    add_subdirectory(native)
endif()

if(SCVI_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
