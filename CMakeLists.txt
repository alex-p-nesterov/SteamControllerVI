cmake_minimum_required(VERSION 3.24)
project(SteamControllerVI VERSION 0.1.0 LANGUAGES C CXX)

option(SCVI_BUILD_PLUGIN "Build the VISE .asi plugin" ON)
option(SCVI_BUILD_TESTS "Build standalone controller mapping tests" ON)
option(SCVI_FETCH_DEPENDENCIES "Download pinned third-party dependencies when not installed" ON)
option(SCVI_ENABLE_TEST_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer for native tests" OFF)
set(VISE_SDK_INCLUDE_DIR "" CACHE PATH "Path to VISE SDK include directory")

if(SCVI_BUILD_PLUGIN OR SCVI_BUILD_TESTS)
    find_package(nlohmann_json 3.12.0 EXACT CONFIG QUIET)

    if(NOT TARGET nlohmann_json::nlohmann_json)
        if(NOT SCVI_FETCH_DEPENDENCIES)
            message(FATAL_ERROR
                "nlohmann_json 3.12.0 is required. Install its CMake package or enable SCVI_FETCH_DEPENDENCIES.")
        endif()

        include(FetchContent)
        set(JSON_BuildTests OFF CACHE INTERNAL "")
        FetchContent_Declare(nlohmann_json
            URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
            URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        )
        FetchContent_MakeAvailable(nlohmann_json)
    endif()
endif()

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
