add_executable(controller_config_tests
    controller_config_tests.cpp
    ../native/src/controller_config.cpp
)

target_include_directories(controller_config_tests PRIVATE
    ../native/include
)

target_link_libraries(controller_config_tests PRIVATE
    nlohmann_json::nlohmann_json
)

target_compile_features(controller_config_tests PRIVATE cxx_std_20)

if(MSVC)
    target_compile_options(controller_config_tests PRIVATE /W4 /WX /permissive-)
else()
    target_compile_options(controller_config_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

add_test(NAME controller_config_tests COMMAND controller_config_tests)

set_tests_properties(controller_config_tests PROPERTIES
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
)
