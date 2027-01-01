cmake_minimum_required(VERSION 3.22)
project(cpp_notepad_host LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(ENABLE_SANITIZERS "Enable ASan and UBSan for host test builds" ON)
option(BUILD_PREVIEW_TOOL "Build optional SDL2 software preview renderer" OFF)

enable_testing()
add_subdirectory(tests)

if(BUILD_PREVIEW_TOOL)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST OFF CACHE BOOL "" FORCE)
    set(SDL_AUDIO OFF CACHE BOOL "" FORCE)
    set(SDL_JOYSTICK OFF CACHE BOOL "" FORCE)
    set(SDL_HAPTIC OFF CACHE BOOL "" FORCE)
    set(SDL_SENSOR OFF CACHE BOOL "" FORCE)
    set(SDL_POWER OFF CACHE BOOL "" FORCE)
    set(SDL_VIDEO ON CACHE BOOL "" FORCE)
    set(SDL_EVENTS ON CACHE BOOL "" FORCE)
    set(SDL_X11 OFF CACHE BOOL "" FORCE)
    set(SDL_WAYLAND OFF CACHE BOOL "" FORCE)
    set(SDL_OPENGL OFF CACHE BOOL "" FORCE)
    set(SDL_OPENGLES OFF CACHE BOOL "" FORCE)
    set(SDL_VULKAN OFF CACHE BOOL "" FORCE)
    add_subdirectory(third_party/SDL2-2.32.10 "${CMAKE_CURRENT_BINARY_DIR}/SDL2")

    set(SDL2TTF_VENDORED ON CACHE BOOL "" FORCE)
    set(SDL2TTF_HARFBUZZ ON CACHE BOOL "" FORCE)
    set(SDL2TTF_SAMPLES OFF CACHE BOOL "" FORCE)
    set(SDL2TTF_INSTALL OFF CACHE BOOL "" FORCE)
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
    add_subdirectory(third_party/SDL2_ttf-2.24.0 "${CMAKE_CURRENT_BINARY_DIR}/SDL2_ttf")

    add_executable(render_preview
        tools/render_preview.cpp
        app/src/main/cpp/src/core/Logger.cpp
        app/src/main/cpp/src/core/PerformanceMetrics.cpp
        app/src/main/cpp/src/core/ThemeManager.cpp
        app/src/main/cpp/src/graphics/Renderer.cpp
        app/src/main/cpp/src/graphics/IconRenderer.cpp
        app/src/main/cpp/src/graphics/TextRenderer.cpp
        app/src/main/cpp/src/editor/Utf8.cpp
        app/src/main/cpp/src/editor/UndoStack.cpp
        app/src/main/cpp/src/editor/Document.cpp
        app/src/main/cpp/src/editor/TextEditor.cpp
        app/src/main/cpp/src/storage/FileStorage.cpp
        app/src/main/cpp/src/storage/NoteManager.cpp
        app/src/main/cpp/src/ui/Button.cpp
        app/src/main/cpp/src/ui/UIManager.cpp
    )
    target_include_directories(render_preview PRIVATE app/src/main/cpp/include)
    target_link_libraries(render_preview PRIVATE SDL2::SDL2-static SDL2_ttf::SDL2_ttf-static)
endif()
