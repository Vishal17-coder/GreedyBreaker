cmake_minimum_required(VERSION 3.20)
project(GreedyBreakerV2 VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

# Warning flags
if(MSVC)
    add_compile_options(/W4 /permissive-)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

include(FetchContent)

# nlohmann/json for robust JSON serialization
FetchContent_Declare(
    nlohmann_json
    URL https://github.com/nlohmann/json/archive/refs/tags/v3.11.3.zip
    URL_HASH SHA256=04022b05d806eb5ff73023c280b68697d12b93e1b7267a0b22a1a39ec7578069
)
FetchContent_MakeAvailable(nlohmann_json)

# Include directories
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Core Static Library
add_library(greedybreaker_core STATIC
    src/core/sha256.cpp
    src/core/types.cpp
    src/core/verification_result.cpp
    src/problems/coin_change.cpp
    src/problems/knapsack_01.cpp
    src/problems/activity_selection.cpp
    src/problems/fractional_knapsack.cpp
    src/problems/huffman_coding.cpp
    src/problems/set_cover.cpp
    src/problems/bin_packing.cpp
    src/search/search_space.cpp
    src/search/search_config.cpp
    src/search/search_engine.cpp
    src/minimization/minimizer.cpp
    src/forensics/forensics.cpp
    src/certifiers/coin_certifier.cpp
    src/certifiers/matroid_certifier.cpp
    src/certifiers/atm_simulator.cpp
    src/labs/labs.cpp
    src/cli/command_router.cpp
)

target_include_directories(greedybreaker_core PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

target_link_libraries(greedybreaker_core PUBLIC
    nlohmann_json::nlohmann_json
)

# Standalone CLI Executable for Automated Subprocess Invocation & Testing
add_executable(greedybreaker_cli
    src/main.cpp
)
target_link_libraries(greedybreaker_cli PRIVATE
    greedybreaker_core
)

if(WIN32)
    # Optional Windows-only best-effort developer code-signing hook (ignored on Linux/macOS and CI)
    add_custom_command(
        TARGET greedybreaker_cli POST_BUILD
        COMMAND powershell -ExecutionPolicy Bypass -File "${CMAKE_CURRENT_SOURCE_DIR}/scripts/sign_binary.ps1" "$<TARGET_FILE:greedybreaker_cli>"
        COMMENT "Optional Windows code-signing for greedybreaker_cli"
    )
endif()

# Enable Testing
option(BUILD_TESTING "Build C++ unit test suite" ON)
if(BUILD_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()
