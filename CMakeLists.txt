cmake_minimum_required(VERSION 3.21)

project(starfish
    VERSION 1.0.0
    DESCRIPTION "Starfish — open-source offline story-mode fursuit mod for ScriptHook VI (VODKA)"
    LANGUAGES CXX
)

# ------------------------------------------------------------------------------
# Global C++20 settings
# ------------------------------------------------------------------------------
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/W4 /permissive- /utf-8 /EHsc)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# ------------------------------------------------------------------------------
# Build options
# ------------------------------------------------------------------------------
option(STARFISH_USE_SHVI
    "Build against a local ScriptHook VI (SHVI) SDK checkout instead of StubGameBridge"
    OFF
)

set(STARFISH_SHVI_SDK "$ENV{SHVI_SDK}" CACHE PATH
    "Path to local ScriptHook VI (shvi) SDK checkout (falls back to SHVI_SDK env var)"
)

option(STARFISH_ENABLE_IMGUI
    "Compile the Dear ImGui F12 overlay"
    ON
)

option(STARFISH_FETCH_DEPS
    "Allow CMake FetchContent to download nlohmann/json and Dear ImGui when not found locally"
    ON
)

option(STARFISH_BUILD_STUB_RUNNER
    "Build the standalone console harness (starfish_stub_runner) for testing without the host game"
    ON
)

# ------------------------------------------------------------------------------
# Dependencies: nlohmann/json & Dear ImGui
# ------------------------------------------------------------------------------
include(FetchContent)

# 1. nlohmann/json (required for config/fursuits.json parsing)
find_package(nlohmann_json CONFIG QUIET)
if(NOT nlohmann_json_FOUND)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/nlohmann_json/CMakeLists.txt")
        add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/third_party/nlohmann_json" EXCLUDE_FROM_ALL)
    elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/json/single_include/nlohmann/json.hpp")
        add_library(nlohmann_json INTERFACE)
        add_library(nlohmann_json::nlohmann_json ALIAS nlohmann_json)
        target_include_directories(nlohmann_json INTERFACE
            "${CMAKE_CURRENT_SOURCE_DIR}/third_party/json/single_include"
        )
    elseif(STARFISH_FETCH_DEPS)
        message(STATUS "[Starfish] Fetching nlohmann/json v3.11.3 via FetchContent...")
        FetchContent_Declare(
            nlohmann_json
            GIT_REPOSITORY https://github.com/nlohmann/json.git
            GIT_TAG        v3.11.3
            GIT_SHALLOW    TRUE
        )
        FetchContent_MakeAvailable(nlohmann_json)
    else()
        message(FATAL_ERROR
            "nlohmann/json not found. Install it via vcpkg/system package, place it under "
            "third_party/nlohmann_json, or configure with -DSTARFISH_FETCH_DEPS=ON."
        )
    endif()
endif()

# 2. Dear ImGui (optional core UI library; backend swapchain hook lives in SHVI integration)
set(STARFISH_HAS_IMGUI 0)
if(STARFISH_ENABLE_IMGUI)
    set(STARFISH_IMGUI_DIR "")
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui/imgui.h")
        set(STARFISH_IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui")
    elseif(STARFISH_FETCH_DEPS)
        message(STATUS "[Starfish] Fetching Dear ImGui v1.91.5 via FetchContent...")
        FetchContent_Declare(
            imgui
            GIT_REPOSITORY https://github.com/ocornut/imgui.git
            GIT_TAG        v1.91.5
            GIT_SHALLOW    TRUE
        )
        # Dear ImGui v1.91.5 ships no CMakeLists.txt, so MakeAvailable only populates
        # the source tree and sets imgui_SOURCE_DIR (no target is added).
        FetchContent_MakeAvailable(imgui)
        set(STARFISH_IMGUI_DIR "${imgui_SOURCE_DIR}")
    else()
        message(WARNING
            "STARFISH_ENABLE_IMGUI=ON but Dear ImGui was not found under third_party/imgui "
            "and STARFISH_FETCH_DEPS=OFF. Building MenuOverlay without ImGui rendering."
        )
    endif()

    if(STARFISH_IMGUI_DIR)
        add_library(starfish_imgui STATIC
            "${STARFISH_IMGUI_DIR}/imgui.cpp"
            "${STARFISH_IMGUI_DIR}/imgui_draw.cpp"
            "${STARFISH_IMGUI_DIR}/imgui_tables.cpp"
            "${STARFISH_IMGUI_DIR}/imgui_widgets.cpp"
        )
        target_include_directories(starfish_imgui PUBLIC "${STARFISH_IMGUI_DIR}")
        set(STARFISH_HAS_IMGUI 1)
    endif()
endif()

# ------------------------------------------------------------------------------
# Optional ScriptHook VI SDK validation
# ------------------------------------------------------------------------------
if(STARFISH_USE_SHVI)
    if(NOT STARFISH_SHVI_SDK)
        message(FATAL_ERROR
            "STARFISH_USE_SHVI=ON requires STARFISH_SHVI_SDK to be set "
            "(via -DSTARFISH_SHVI_SDK=<path> or the SHVI_SDK environment variable)."
        )
    endif()
    if(NOT EXISTS "${STARFISH_SHVI_SDK}")
        message(FATAL_ERROR "STARFISH_SHVI_SDK path does not exist: ${STARFISH_SHVI_SDK}")
    endif()
    message(STATUS "[Starfish] Building in SHVI mode using SDK: ${STARFISH_SHVI_SDK}")
else()
    message(STATUS "[Starfish] Building in STUB mode (StubGameBridge active; no SHVI SDK required)")
endif()

# ------------------------------------------------------------------------------
# Shared core library (reused by starfish.asi and starfish_stub_runner)
# ------------------------------------------------------------------------------
set(STARFISH_CORE_SOURCES
    src/data/RegistryLoader.cpp
    src/game/StubGameBridge.cpp
    src/game/ShviGameBridge.cpp
    src/core/SuitController.cpp
    src/ui/MenuOverlay.cpp
)

add_library(starfish_core STATIC ${STARFISH_CORE_SOURCES})

target_include_directories(starfish_core
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

target_link_libraries(starfish_core
    PUBLIC
        nlohmann_json::nlohmann_json
)

if(STARFISH_HAS_IMGUI)
    target_link_libraries(starfish_core PUBLIC starfish_imgui)
endif()

target_compile_definitions(starfish_core
    PUBLIC
        STARFISH_USE_SHVI=$<BOOL:${STARFISH_USE_SHVI}>
        STARFISH_HAS_IMGUI=${STARFISH_HAS_IMGUI}
        STARFISH_VERSION="${PROJECT_VERSION}"
)

if(WIN32)
    target_compile_definitions(starfish_core
        PUBLIC
            WIN32_LEAN_AND_MEAN
            NOMINMAX
            UNICODE
            _UNICODE
    )
endif()

if(STARFISH_USE_SHVI)
    # TODO: Confirm exact include/lib directory layout of your local SHVI SDK checkout
    # before uncommenting any specific .lib target below.
    if(EXISTS "${STARFISH_SHVI_SDK}/include")
        target_include_directories(starfish_core PUBLIC "${STARFISH_SHVI_SDK}/include")
    else()
        target_include_directories(starfish_core PUBLIC "${STARFISH_SHVI_SDK}")
    endif()

    if(EXISTS "${STARFISH_SHVI_SDK}/lib")
        target_link_directories(starfish_core PUBLIC "${STARFISH_SHVI_SDK}/lib")
    endif()
endif()

# ------------------------------------------------------------------------------
# Plugin target: starfish.asi
# ------------------------------------------------------------------------------
add_library(starfish SHARED
    src/main.cpp
)

target_link_libraries(starfish PRIVATE starfish_core)

if(WIN32)
    target_link_libraries(starfish PRIVATE user32)
endif()

set_target_properties(starfish PROPERTIES
    PREFIX ""
    OUTPUT_NAME "starfish"
    SUFFIX ".asi"
)

# ------------------------------------------------------------------------------
# Companion plugin target: starfish_tint.asi (live COutfitItem tint/mask bridge)
# ------------------------------------------------------------------------------
if(WIN32)
    add_library(starfish_tint SHARED
        src/tint/StarfishTintPlugin.cpp
    )

    target_link_libraries(starfish_tint
        PRIVATE
            nlohmann_json::nlohmann_json
            psapi
    )

    target_compile_definitions(starfish_tint
        PRIVATE
            WIN32_LEAN_AND_MEAN
            NOMINMAX
            UNICODE
            _UNICODE
    )

    set_target_properties(starfish_tint PROPERTIES
        PREFIX ""
        OUTPUT_NAME "starfish_tint"
        SUFFIX ".asi"
    )
endif()

# Copy default registry alongside the built .asi for convenient deployment
add_custom_command(TARGET starfish POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:starfish>/config"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/config/fursuits.json"
        "$<TARGET_FILE_DIR:starfish>/config/fursuits.json"
    COMMENT "Copying config/fursuits.json alongside starfish.asi"
)

# ------------------------------------------------------------------------------
# Optional standalone stub test runner
# ------------------------------------------------------------------------------
if(STARFISH_BUILD_STUB_RUNNER AND NOT STARFISH_USE_SHVI)
    add_executable(starfish_stub_runner
        src/stub_runner.cpp
    )
    target_link_libraries(starfish_stub_runner PRIVATE starfish_core)

    add_custom_command(TARGET starfish_stub_runner POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:starfish_stub_runner>/config"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/config/fursuits.json"
            "$<TARGET_FILE_DIR:starfish_stub_runner>/config/fursuits.json"
        COMMENT "Copying config/fursuits.json alongside starfish_stub_runner"
    )
endif()

# ------------------------------------------------------------------------------
# Unit tests (CTest)
# ------------------------------------------------------------------------------
if(NOT STARFISH_USE_SHVI)
    include(CTest)

    add_executable(starfish_unit_tests
        tests/StarfishUnitTests.cpp
    )
    target_link_libraries(starfish_unit_tests PRIVATE starfish_core)

    add_test(NAME starfish_unit_tests COMMAND starfish_unit_tests)
endif()
