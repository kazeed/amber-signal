cmake_minimum_required(VERSION 3.22)

project(AmberSignal LANGUAGES CXX)

function(amber_signal_enable_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$")
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror
        )
    endif()
endfunction()

add_library(amber_signal_dsp STATIC src/sample_rate.cpp)
target_include_directories(amber_signal_dsp PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/include>"
)
target_compile_features(amber_signal_dsp PUBLIC cxx_std_20)
set_target_properties(amber_signal_dsp PROPERTIES CXX_EXTENSIONS OFF)
amber_signal_enable_warnings(amber_signal_dsp)

include(CTest)
if(BUILD_TESTING)
    add_executable(amber_signal_dsp_tests tests/sample_rate_test.cpp)
    target_link_libraries(amber_signal_dsp_tests PRIVATE amber_signal_dsp)
    set_target_properties(amber_signal_dsp_tests PROPERTIES CXX_EXTENSIONS OFF)
    amber_signal_enable_warnings(amber_signal_dsp_tests)
    add_test(NAME dsp.sample_rate COMMAND amber_signal_dsp_tests)
endif()
