cmake_minimum_required(VERSION 3.24)
project(SteamControllerVI VERSION 0.1.0 LANGUAGES C CXX)

option(SCVI_BUILD_PLUGIN "Build the VISE .asi plugin" ON)
option(SCVI_BUILD_TESTS "Build standalone controller mapping tests" ON)
option(SCVI_BUILD_INPUT_PROBE "Build the standalone SDL3 controller probe" OFF)
option(SCVI_FETCH_DEPENDENCIES "Download pinned third-party dependencies when not installed" ON)
option(SCVI_ENABLE_TEST_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer for native tests" OFF)
set(SCVI_SDL_VERSION "3.4.22" CACHE STRING "Pinned SDL3 version for physical controller input")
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

if(SCVI_BUILD_PLUGIN OR SCVI_BUILD_INPUT_PROBE)
    find_package(SDL3 \${SCVI_SDL_VERSION} EXACT CONFIG QUIET COMPONENTS SDL3-static)

    if(NOT TARGET SDL3::SDL3-static)
        if(NOT SCVI_FETCH_DEPENDENCIES)
            message(FATAL_ERROR
                "SDL3 \${SCVI_SDL_VERSION} static is required. Install the matching CMake package or enable SCVI_FETCH_DEPENDENCIES.")
        endif()

        include(FetchContent)
        set(SDL_SHARED OFF CACHE BOOL "" FORCE)
        set(SDL_STATIC ON CACHE BOOL "" FORCE)
        set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
        set(SDL_TESTS OFF CACHE BOOL "" FORCE)
        set(SDL_DISABLE_INSTALL ON CACHE BOOL "" FORCE)
        set(SDL_DISABLE_INSTALL_DOCS ON CACHE BOOL "" FORCE)
        set(SDL_INSTALL_TESTS OFF CACHE BOOL "" FORCE)

        FetchContent_Declare(SDL3
            URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz
            URL_HASH SHA256=60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        )
        FetchContent_MakeAvailable(SDL3)
    endif()

    if(NOT TARGET SDL3::SDL3-static)
        message(FATAL_ERROR "SDL3 was found, but the SDL3::SDL3-static target is unavailable.")
    endif()

    if(SCVI_BUILD_PLUGIN AND NOT EXISTS "\${VISE_SDK_INCLUDE_DIR}/vise.h")
        message(FATAL_ERROR
            "VISE SDK header not found. Configure with -DVISE_SDK_INCLUDE_DIR=<sdk>/include")
    endif()

    add_subdirectory(native)
endif()

if(SCVI_BUILD_INPUT_PROBE)
    add_subdirectory(tools)
endif()

if(SCVI_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
