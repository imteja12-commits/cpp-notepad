cmake_minimum_required(VERSION 3.22.1)
project(cpp_notepad LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Paths to vendored SDL2 & SDL2_ttf (relative to app/src/main/cpp)
get_filename_component(PROJECT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
set(SDL2_DIR "${PROJECT_ROOT}/third_party/SDL2-2.32.10")
set(SDL2_TTF_DIR "${PROJECT_ROOT}/third_party/SDL2_ttf-2.24.0")

# Configure SDL2 build cleanly for a lightweight productivity app
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
set(SDL_AUDIO OFF CACHE BOOL "" FORCE)
set(SDL_JOYSTICK ON CACHE BOOL "" FORCE)
set(SDL_HAPTIC ON CACHE BOOL "" FORCE)
set(SDL_SENSOR OFF CACHE BOOL "" FORCE)
set(SDL_POWER ON CACHE BOOL "" FORCE)
set(SDL_VIDEO ON CACHE BOOL "" FORCE)
set(SDL_EVENTS ON CACHE BOOL "" FORCE)

add_subdirectory("${SDL2_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/SDL2")

# Configure SDL2_ttf with vendored FreeType & HarfBuzz for Unicode shaping
set(SDL2TTF_VENDORED ON CACHE BOOL "" FORCE)
set(SDL2TTF_HARFBUZZ ON CACHE BOOL "" FORCE)
set(SDL2TTF_SAMPLES OFF CACHE BOOL "" FORCE)
set(SDL2TTF_INSTALL OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS ON CACHE BOOL "" FORCE)

add_subdirectory("${SDL2_TTF_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/SDL2_ttf")

set(NOTEPAD_SOURCES
    src/main.cpp
    src/core/Application.cpp
    src/core/Logger.cpp
    src/core/PerformanceMetrics.cpp
    src/core/ThemeManager.cpp
    src/graphics/Renderer.cpp
    src/graphics/IconRenderer.cpp
    src/graphics/TextRenderer.cpp
    src/editor/Utf8.cpp
    src/editor/UndoStack.cpp
    src/editor/Document.cpp
    src/editor/TextEditor.cpp
    src/storage/FileStorage.cpp
    src/storage/NoteManager.cpp
    src/ui/Button.cpp
    src/ui/UIManager.cpp
    src/platform/InputManager.cpp
    src/platform/PlatformBridge.cpp
)

add_library(cpp_notepad SHARED ${NOTEPAD_SOURCES})

target_include_directories(cpp_notepad PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_compile_options(cpp_notepad PRIVATE
    -Wall
    -Wextra
    -Wpedantic
    -Wno-unused-parameter
    $<$<CONFIG:Release>:-O2>
    $<$<CONFIG:Debug>:-O0 -g>
)

# Android 15/16 16KB page-size alignment compliance
if(ANDROID)
    target_link_options(cpp_notepad PRIVATE
        "-Wl,-z,max-page-size=16384"
    )
    find_library(ANDROID_LOG_LIB log)
    find_library(ANDROID_LIB android)
endif()

target_link_libraries(cpp_notepad PRIVATE
    SDL2::SDL2
    SDL2_ttf::SDL2_ttf
    $<$<BOOL:${ANDROID}>:${ANDROID_LOG_LIB}>
    $<$<BOOL:${ANDROID}>:${ANDROID_LIB}>
)
