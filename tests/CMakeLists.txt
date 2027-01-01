cmake_minimum_required(VERSION 3.24)

set(SCVI_TEST_SOURCES
    test_main.cpp
    unit/config/controller_config_tests.cpp
    unit/backend/input_values_tests.cpp
    unit/backend/steam_controller_mapping_tests.cpp
    ../native/src/controller_config.cpp
    ../native/src/backend/input_values.cpp
    ../native/src/backend/steam_controller_mapping.cpp
)

add_executable(scvi_tests ${SCVI_TEST_SOURCES})

target_include_directories(scvi_tests PRIVATE
    ../native/include
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(scvi_tests PRIVATE
    nlohmann_json::nlohmann_json
)

target_compile_features(scvi_tests PRIVATE cxx_std_20)

if(MSVC)
    target_compile_options(scvi_tests PRIVATE /W4 /WX /permissive-)
else()
    target_compile_options(scvi_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

if(SCVI_ENABLE_TEST_SANITIZERS)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(scvi_tests PRIVATE
            -fsanitize=address,undefined
            -fno-omit-frame-pointer
        )
        target_link_options(scvi_tests PRIVATE
            -fsanitize=address,undefined
        )
    else()
        message(FATAL_ERROR
            "SCVI_ENABLE_TEST_SANITIZERS requires a GCC or Clang compiler.")
    endif()
endif()

add_test(NAME scvi_unit_tests COMMAND scvi_tests)

set_tests_properties(scvi_unit_tests PROPERTIES
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
    LABELS "unit;native;config;input"
)
