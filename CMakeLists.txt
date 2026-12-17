cmake_minimum_required(VERSION 3.22)

project(HyperSpaceReverb VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(HYPERSPACE_BUILD_TESTS  "Build CTest unit/integration tests (no JUCE)" ON)
option(HYPERSPACE_BUILD_TOOLS  "Build hyperspace_render CLI and benchmark"     ON)
option(HYPERSPACE_BUILD_PLUGIN "Build the JUCE VST3 plugin (needs JUCE)"       OFF)
option(HYPERSPACE_BUILD_STANDALONE "Also build the JUCE Standalone format"     OFF)
option(HYPERSPACE_FETCH_JUCE   "Explicitly allow FetchContent of pinned JUCE"  OFF)
option(HYPERSPACE_SANITIZE     "Build with AddressSanitizer + UBSan (GCC/Clang)" OFF)
set(HYPERSPACE_JUCE_DIR "" CACHE PATH "Path to a local JUCE source checkout (pinned: 9.0.7)")

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Build identifier embedded in CLI metrics (reproducibility). No network access.
set(HYPERSPACE_BUILD_ID "${PROJECT_VERSION}")
find_package(Git QUIET)
if(GIT_FOUND)
    execute_process(COMMAND ${GIT_EXECUTABLE} rev-parse --short HEAD
                    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
                    OUTPUT_VARIABLE _hs_git OUTPUT_STRIP_TRAILING_WHITESPACE
                    ERROR_QUIET RESULT_VARIABLE _hs_git_res)
    if(_hs_git_res EQUAL 0 AND _hs_git)
        set(HYPERSPACE_BUILD_ID "${PROJECT_VERSION}+${_hs_git}")
    endif()
endif()

function(hyperspace_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion)
    endif()
endfunction()

if(HYPERSPACE_SANITIZE AND NOT MSVC)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined)
    add_link_options(-fsanitize=address,undefined)
endif()

# ---------------------------------------------------------------- DSP core
add_library(hyperspace_dsp STATIC
    src/dsp/Parameters.cpp
    src/dsp/Presets.cpp
    src/dsp/Topology.cpp
    src/dsp/InputDiffusor.cpp
    src/dsp/FdnEngine.cpp
    src/dsp/HyperSpaceReverb.cpp)
target_include_directories(hyperspace_dsp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(hyperspace_dsp PUBLIC cxx_std_17)
set_target_properties(hyperspace_dsp PROPERTIES POSITION_INDEPENDENT_CODE ON)
hyperspace_warnings(hyperspace_dsp)

# ---------------------------------------------------------------- analysis + tools
if(HYPERSPACE_BUILD_TOOLS OR HYPERSPACE_BUILD_TESTS)
    add_library(hyperspace_analysis STATIC
        tools/render/Wav.cpp
        tools/render/Metrics.cpp)
    target_include_directories(hyperspace_analysis PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/tools/render)
    target_link_libraries(hyperspace_analysis PUBLIC hyperspace_dsp)
    hyperspace_warnings(hyperspace_analysis)
endif()

if(HYPERSPACE_BUILD_TOOLS)
    add_executable(hyperspace_render tools/render/main.cpp)
    target_link_libraries(hyperspace_render PRIVATE hyperspace_analysis)
    target_compile_definitions(hyperspace_render PRIVATE HYPERSPACE_BUILD_ID="${HYPERSPACE_BUILD_ID}")
    hyperspace_warnings(hyperspace_render)

    add_executable(hyperspace_bench tools/bench/main.cpp)
    target_link_libraries(hyperspace_bench PRIVATE hyperspace_dsp)
    target_compile_definitions(hyperspace_bench PRIVATE HYPERSPACE_BUILD_ID="${HYPERSPACE_BUILD_ID}")
    hyperspace_warnings(hyperspace_bench)
endif()

# ---------------------------------------------------------------- tests
if(HYPERSPACE_BUILD_TESTS)
    enable_testing()
    add_executable(hyperspace_tests
        tests/main.cpp
        tests/test_components.cpp
        tests/test_engine.cpp
        tests/test_integration.cpp
        tests/test_acoustics.cpp)
    target_link_libraries(hyperspace_tests PRIVATE hyperspace_dsp hyperspace_analysis)
    target_include_directories(hyperspace_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    hyperspace_warnings(hyperspace_tests)

    # Fixed test IDs from TEST_PLAN.md. Each runs as its own CTest case.
    set(HYPERSPACE_TEST_IDS
        A01 A02 A03 A04 A05 A06 A07 A08 A09 A10 A11 A12
        B01 B02 B03 B04 B05 B06 B07 B08 B09 B10
        C01 C02 C03 C04
        D01 D02)
    foreach(tid IN LISTS HYPERSPACE_TEST_IDS)
        add_test(NAME ${tid} COMMAND hyperspace_tests ${tid})
    endforeach()
    set_tests_properties(B07 PROPERTIES TIMEOUT 1500)
    # The test binary verifies every ID is registered (no silently skipped IDs).
    add_test(NAME registry COMMAND hyperspace_tests --check-registry ${HYPERSPACE_TEST_IDS})
endif()

# ---------------------------------------------------------------- plugin
if(HYPERSPACE_BUILD_PLUGIN)
    enable_language(C) # required by JUCE; the core itself is C++ only
    if(HYPERSPACE_JUCE_DIR)
        if(NOT EXISTS "${HYPERSPACE_JUCE_DIR}/CMakeLists.txt")
            message(FATAL_ERROR "HYPERSPACE_JUCE_DIR='${HYPERSPACE_JUCE_DIR}' is not a JUCE source directory")
        endif()
        add_subdirectory(${HYPERSPACE_JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE EXCLUDE_FROM_ALL)
    elseif(HYPERSPACE_FETCH_JUCE)
        include(FetchContent)
        FetchContent_Declare(JUCE
            GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
            GIT_TAG ae9ad0d7bc5f7a96d11c69b23c1560132aadb99a # 9.0.7
            GIT_SHALLOW FALSE)
        FetchContent_MakeAvailable(JUCE)
    else()
        message(FATAL_ERROR
            "HYPERSPACE_BUILD_PLUGIN=ON needs JUCE. Pass -DHYPERSPACE_JUCE_DIR=/path/to/JUCE "
            "(tested: tag 9.0.7) or explicitly -DHYPERSPACE_FETCH_JUCE=ON.")
    endif()
    add_subdirectory(src/plugin)
endif()
