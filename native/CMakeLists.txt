add_library(SteamControllerVI MODULE
    src/plugin.cpp
    src/controller_config.cpp
    src/game_context.cpp
    src/vise_game_context_provider.cpp
)

target_include_directories(SteamControllerVI PRIVATE
    "${VISE_SDK_INCLUDE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(SteamControllerVI PRIVATE
    nlohmann_json::nlohmann_json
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
