add_executable(scvi_input_probe
    input_probe.cpp
)

target_link_libraries(scvi_input_probe PRIVATE
    scvi_input_backend
)

target_compile_features(scvi_input_probe PRIVATE cxx_std_20)
set_target_properties(scvi_input_probe PROPERTIES CXX_EXTENSIONS OFF)

if(MSVC)
    target_compile_options(scvi_input_probe PRIVATE /W4 /WX /permissive-)
else()
    target_compile_options(scvi_input_probe PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()
