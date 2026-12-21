if(CMAKE_VERSION VERSION_LESS 3.25)
    message(FATAL_ERROR "The pinned VST3 SDK requires CMake >= 3.25 (DSP-only builds need 3.22).")
endif()
set(AMBER_VST3_SDK_ROOT "" CACHE PATH "Explicitly staged official VST3 SDK 3.8.1")
find_package(Git REQUIRED)
# Check the complete enabled source closure, including tracked local modifications.
set(sdk_modules . base cmake pluginterfaces public.sdk)
set(sdk_pins
    3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96
    fcf9da0bd27a16f7f03773a3a39822f28f5c8477
    054c9143cbb8d47fc4694e473f2ee3b4d951a8f5
    4f547e8e102b47de4a8b8aaf343c73b700786372
    586dc5e6c8012c3e4b01c79389375cbe96bdb1da)
foreach(module pin IN ZIP_LISTS sdk_modules sdk_pins)
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${AMBER_VST3_SDK_ROOT}/${module}" rev-parse HEAD
        RESULT_VARIABLE result OUTPUT_VARIABLE revision OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(NOT result EQUAL 0 OR NOT revision STREQUAL pin)
        message(FATAL_ERROR "Stage the pinned SDK before configuring: ${module} must be ${pin}. See doc/19-vst3-adapter.md")
    endif()
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${AMBER_VST3_SDK_ROOT}/${module}" diff HEAD --quiet
        RESULT_VARIABLE dirty)
    if(NOT dirty EQUAL 0)
        message(FATAL_ERROR "SDK ${module} has tracked modifications; use the documented clean pin.")
    endif()
endforeach()
if(AMBER_NV_DIAGNOSTICS)
    message(FATAL_ERROR "The VST3 callback must not contain the optional DSP diagnostic I/O/timers.")
endif()
set(SMTG_ENABLE_VSTGUI_SUPPORT OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VST3_PLUGIN_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VST3_HOSTING_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SMTG_CREATE_PLUGIN_LINK OFF CACHE BOOL "" FORCE)
set(SMTG_RUN_VST_VALIDATOR OFF CACHE BOOL "" FORCE)
# Module metadata is generated locally by the pinned SDK utility.
set(SMTG_CREATE_MODULE_INFO ON CACHE BOOL "" FORCE)
add_subdirectory("${AMBER_VST3_SDK_ROOT}" "${CMAKE_CURRENT_BINARY_DIR}/sdk" EXCLUDE_FROM_ALL)

# SDK helpers invoked by an external adapter need these paths in their caller scope.
set(SDK_ROOT "${AMBER_VST3_SDK_ROOT}")
set(public_sdk_SOURCE_DIR "${SDK_ROOT}/public.sdk")
set(pluginterfaces_SOURCE_DIR "${SDK_ROOT}/pluginterfaces")
set_target_properties(amber_signal_dsp PROPERTIES POSITION_INDEPENDENT_CODE ON)
add_library(amber_signal_vst3_adapter STATIC adapter.cpp)
target_include_directories(amber_signal_vst3_adapter PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_include_directories(amber_signal_vst3_adapter SYSTEM PUBLIC "${AMBER_VST3_SDK_ROOT}")
target_link_libraries(amber_signal_vst3_adapter PUBLIC amber_signal_dsp sdk)
target_compile_features(amber_signal_vst3_adapter PUBLIC cxx_std_20)
set_target_properties(amber_signal_vst3_adapter PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_EXTENSIONS OFF)
amber_signal_enable_warnings(amber_signal_vst3_adapter)

project(AmberSignalNV VERSION 0.1.0 LANGUAGES CXX)
smtg_add_vst3plugin(amber_signal_nv PACKAGE_NAME "Amber Signal NV Offline" SOURCES_LIST factory.cpp)
target_link_libraries(amber_signal_nv PRIVATE amber_signal_vst3_adapter)
set_target_properties(amber_signal_nv PROPERTIES CXX_EXTENSIONS OFF)
amber_signal_enable_warnings(amber_signal_nv)
# Preserve every enabled SDK module's notice with the experimental bundle.
# The SDK resource helper substitutes $(TargetFileName) on MSBuild, hiding
# spaces from CMake's quoting. Keep the full path and use VERBATIM instead.
get_target_property(nv_bundle_path amber_signal_nv SMTG_PLUGIN_PACKAGE_PATH)
get_target_property(nv_resources_path amber_signal_nv SMTG_PLUGIN_PACKAGE_RESOURCES)
set(nv_sdk_notice "${nv_bundle_path}/${nv_resources_path}/LICENSE.txt")
add_custom_command(OUTPUT "${nv_sdk_notice}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${nv_bundle_path}/${nv_resources_path}"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${AMBER_VST3_SDK_ROOT}/LICENSE.txt" "${nv_sdk_notice}"
    DEPENDS "${AMBER_VST3_SDK_ROOT}/LICENSE.txt"
    VERBATIM)
target_sources(amber_signal_nv PRIVATE "${nv_sdk_notice}")
if(BUILD_TESTING)
    add_library(amber_vst3_test_support STATIC
        "${AMBER_VST3_SDK_ROOT}/public.sdk/source/common/memorystream.cpp")
    target_link_libraries(amber_vst3_test_support PUBLIC sdk)
    add_executable(amber_signal_vst3_tests ../../tests/vst3_adapter_test.cpp)
    target_link_libraries(amber_signal_vst3_tests PRIVATE amber_signal_vst3_adapter sdk_hosting amber_vst3_test_support)
    add_dependencies(amber_signal_vst3_tests validator)
    set_target_properties(amber_signal_vst3_tests PROPERTIES CXX_EXTENSIONS OFF)
    amber_signal_enable_warnings(amber_signal_vst3_tests)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_link_options(amber_signal_vst3_tests PRIVATE
            -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc -Wl,--wrap=aligned_alloc)
    endif()
    add_test(NAME vst3.adapter COMMAND amber_signal_vst3_tests)
    add_test(NAME vst3.validator COMMAND validator
        "$<TARGET_GENEX_EVAL:amber_signal_nv,$<TARGET_PROPERTY:amber_signal_nv,SMTG_PLUGIN_PACKAGE_PATH>>")
endif()
