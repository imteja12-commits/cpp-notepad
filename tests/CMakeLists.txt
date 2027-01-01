set(SRC_ROOT "${CMAKE_SOURCE_DIR}/app/src/main/cpp")

add_library(notepad_core STATIC
    "${SRC_ROOT}/src/core/ThemeManager.cpp"
    "${SRC_ROOT}/src/core/PerformanceMetrics.cpp"
    "${SRC_ROOT}/src/editor/Utf8.cpp"
    "${SRC_ROOT}/src/editor/UndoStack.cpp"
    "${SRC_ROOT}/src/editor/Document.cpp"
    "${SRC_ROOT}/src/storage/FileStorage.cpp"
    "${SRC_ROOT}/src/storage/NoteManager.cpp"
)

target_include_directories(notepad_core PUBLIC "${SRC_ROOT}/include")
target_compile_options(notepad_core PRIVATE -Wall -Wextra -Wpedantic -Werror)

add_executable(notepad_tests
    test_main.cpp
    test_utf8.cpp
    test_document.cpp
    test_storage.cpp
)

target_include_directories(notepad_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(notepad_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(notepad_tests PRIVATE notepad_core)

if(ENABLE_SANITIZERS)
    target_compile_options(notepad_core PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer -g)
    target_compile_options(notepad_tests PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer -g)
    target_link_options(notepad_tests PRIVATE -fsanitize=address,undefined)
endif()

add_test(NAME notepad_unit_tests COMMAND notepad_tests)
