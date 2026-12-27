#pragma once

#include "macky/boot_screen.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace sims2 {

/// One picture of the game, BGRA8 premultiplied, rows top to bottom.
struct BootImage {
    uint32_t width = 0, height = 0;
    std::vector<uint32_t> pixels;
};

/// The game's own loading screen, read at run time from the player's copy (ui.package). Never kept on disk or in git.
struct BootArt {
    BootImage plate; // blurred neighborhood map, glass panel and 7x5 tiles, in its finished state (1300x980)
    BootImage logo;  // logo of the pack the exe belongs to, cropped to what is visible; may be empty
};

/// `game_root`: Install::game_root, Steam or Ultimate Collection layout. Null when the plate is not there.
std::shared_ptr<const BootArt> LoadBootArt(const std::string& game_root);

/// Renderer of the loading screen on top of that art. It keeps its scaled layers and the moment each tile lit up, so
/// one renderer belongs to one screen and is called from one thread.
macky::boot_screen::ScreenRenderer MakeOriginalBootRenderer(std::shared_ptr<const BootArt> art);

} // namespace sims2
