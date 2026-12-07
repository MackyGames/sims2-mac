// "Preparing the game" for The Sims 2: glue between macky::prepare (macky-core) and the boot screen.
// Kept out of main.cpp on purpose: main() only calls PrepareGame() and InstallPipelineProgressTitle().
#pragma once

#include "macky/boot_screen.hpp"

#include <functional>
#include <string>

struct SDL_Window;

namespace sims2 {

struct PrepareParams {
    std::string exe_path;
    std::string state_dir;                           // ~/Library/Application Support/MackyGames/TheSims2
    std::string local_coverage_dir;                  // where the recorder and the seed write coverage
    std::string module_path;                         // "" = state_dir/sims2_native.dylib
    // Decrypted-code snapshot of a protected exe (Steam): the module is lifted from it and its image hash is
    // the decrypted one. "" = the exe's own bytes (rld-s2mg, with --lift-section .securom).
    std::string image_snapshot;
    std::function<void(const macky::boot_screen::State&)> draw; // draws one frame of the boot screen
};

struct PrepareOutcome {
    std::string native_module;  // module to load ("" = interpreter)
    bool quit = false;          // the user closed the window while waiting
    std::string summary;        // one line for the log
};

// Resolves the helper and the coverage inside the .app, evaluates, shows the progress screen only
// when the game has to wait (first run), and starts the background build when an old module is still
// valid. Honors MACKY_PREPARE=0.
PrepareOutcome PrepareGame(const PrepareParams& params);

// Shows "Pipelines n of N" in the window title while MetalBackend prepares pipelines inside
// CreateDevice (the device, and so the boot screen, does not exist yet). Call before CreateDevice.
void InstallPipelineProgressTitle(SDL_Window* window);

}  // namespace sims2
