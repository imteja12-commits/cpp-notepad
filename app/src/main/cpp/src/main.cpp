#include "core/Application.hpp"
#include "core/Logger.hpp"

#include <SDL.h>

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    notepad::Application app;
    if (!app.init()) {
        notepad::Logger::error("Main", "Application initialization failed");
        return 1;
    }
    const int exitCode = app.run();
    app.shutdown();
    return exitCode;
}
