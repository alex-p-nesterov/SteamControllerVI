add_library(scvi_input_backend STATIC
    src/backend/input_values.cpp
    src/backend/steam_controller_mapping.cpp
    src/backend/sdl3_backend.cpp
)

target_include_directories(scvi_input_backend PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(scvi_input_backend PUBLIC
    SDL3::SDL3-static
)

target_compile_features(scvi_input_backend PUBLIC cxx_std_20)
set_target_properties(scvi_input_backend PROPERTIES
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON
)

if(MSVC)
    target_compile_options(scvi_input_backend PRIVATE /W4 /WX /permissive-)
else()
    target_compile_options(scvi_input_backend PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

if(SCVI_BUILD_PLUGIN)
    add_library(SteamControllerVI MODULE
        src/plugin.cpp
        src/controller_config.cpp
    )

    target_include_directories(SteamControllerVI PRIVATE
        "${VISE_SDK_INCLUDE_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )

    target_link_libraries(SteamControllerVI PRIVATE
        nlohmann_json::nlohmann_json
        scvi_input_backend
    )

    target_compile_features(SteamControllerVI PRIVATE cxx_std_20)
    set_target_properties(SteamControllerVI PROPERTIES
        CXX_EXTENSIONS OFF
        PREFIX ""
        OUTPUT_NAME "SteamControllerVI"
        SUFFIX ".asi"
    )

    if(MSVC)
        target_compile_options(SteamControllerVI PRIVATE /W4 /WX /permissive-)
    else()
        target_compile_options(SteamControllerVI PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()
endif()
