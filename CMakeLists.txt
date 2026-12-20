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

add_library(amber_signal_dsp STATIC src/sample_rate.cpp src/nv_linear.cpp src/nv_nonlinear.cpp src/nv_circuit.cpp src/nv_oversampling.cpp)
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

    foreach(test_name IN ITEMS nv_linear nv_transfer nv_nonlinear nv_oversampling nv_structured nv_schur)
        add_executable(amber_signal_${test_name}_tests tests/${test_name}_test.cpp)
        target_link_libraries(amber_signal_${test_name}_tests PRIVATE amber_signal_dsp)
        set_target_properties(amber_signal_${test_name}_tests PROPERTIES CXX_EXTENSIONS OFF)
        amber_signal_enable_warnings(amber_signal_${test_name}_tests)
        add_test(NAME dsp.${test_name} COMMAND amber_signal_${test_name}_tests)
    endforeach()
endif()

# Explicit offline evidence tool. It is not needed to build or test the library.
add_executable(amber_signal_nv_solver_probe EXCLUDE_FROM_ALL tools/ngspice/ba283-nv/nv_solver_probe.cpp)
target_include_directories(amber_signal_nv_solver_probe PRIVATE src)
target_link_libraries(amber_signal_nv_solver_probe PRIVATE amber_signal_dsp)
set_target_properties(amber_signal_nv_solver_probe PROPERTIES CXX_EXTENSIONS OFF)
amber_signal_enable_warnings(amber_signal_nv_solver_probe)

add_executable(amber_signal_nv_benchmark tools/benchmark/nv_benchmark.cpp)
target_link_libraries(amber_signal_nv_benchmark PRIVATE amber_signal_dsp)
set_target_properties(amber_signal_nv_benchmark PROPERTIES CXX_EXTENSIONS OFF)
target_compile_definitions(amber_signal_nv_benchmark PRIVATE
    AMBER_NV_BUILD="$<CONFIG>"
    AMBER_NV_COMPILER="${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}"
    AMBER_NV_PLATFORM="${CMAKE_SYSTEM_NAME} ${CMAKE_SYSTEM_VERSION} ${CMAKE_SYSTEM_PROCESSOR}"
)
amber_signal_enable_warnings(amber_signal_nv_benchmark)
if(BUILD_TESTING)
    add_test(NAME dsp.nv_benchmark_contract
        COMMAND "${CMAKE_COMMAND}" "-DBENCHMARK=$<TARGET_FILE:amber_signal_nv_benchmark>"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/nv_benchmark_contract.cmake")
endif()

option(AMBER_NV_DIAGNOSTICS "Instrument the offline NV solver (timers and targeted traces)" OFF)
if(AMBER_NV_DIAGNOSTICS)
    target_compile_definitions(amber_signal_dsp PRIVATE AMBER_NV_DIAGNOSTICS)
endif()

add_executable(amber_signal_nv_solver_checks EXCLUDE_FROM_ALL tools/benchmark/nv_solver_checks.cpp)
target_include_directories(amber_signal_nv_solver_checks PRIVATE src)
target_link_libraries(amber_signal_nv_solver_checks PRIVATE amber_signal_dsp)
set_target_properties(amber_signal_nv_solver_checks PROPERTIES CXX_EXTENSIONS OFF)
amber_signal_enable_warnings(amber_signal_nv_solver_checks)

# Thread CPU clock evidence tool, separate from the portable offline library.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(amber_signal_nv_linear_benchmark EXCLUDE_FROM_ALL tools/benchmark/nv_linear_benchmark.cpp)
    set_target_properties(amber_signal_nv_linear_benchmark PROPERTIES CXX_EXTENSIONS OFF)
    target_include_directories(amber_signal_nv_linear_benchmark PRIVATE src)
    target_link_libraries(amber_signal_nv_linear_benchmark PRIVATE amber_signal_dsp)
    amber_signal_enable_warnings(amber_signal_nv_linear_benchmark)
endif()

# B5 mathematical feasibility gate: offline kernels, never a processing selector.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(amber_signal_nv_schur_feasibility tools/benchmark/nv_schur_feasibility.cpp)
    target_include_directories(amber_signal_nv_schur_feasibility PRIVATE src)
    target_link_libraries(amber_signal_nv_schur_feasibility PRIVATE amber_signal_dsp)
    set_target_properties(amber_signal_nv_schur_feasibility PROPERTIES CXX_EXTENSIONS OFF)
    amber_signal_enable_warnings(amber_signal_nv_schur_feasibility)
    set(AMBER_NV_B3_KERNEL_SOURCE "" CACHE FILEPATH "Explicitly staged original B3 kernel for offline comparison")
    if(AMBER_NV_B3_KERNEL_SOURCE)
        target_sources(amber_signal_nv_schur_feasibility PRIVATE "${AMBER_NV_B3_KERNEL_SOURCE}")
        target_compile_definitions(amber_signal_nv_schur_feasibility PRIVATE AMBER_NV_B3_KERNEL)
    endif()
    if(BUILD_TESTING)
        add_test(NAME dsp.nv_schur_feasibility COMMAND amber_signal_nv_schur_feasibility --quick)
    endif()
endif()
