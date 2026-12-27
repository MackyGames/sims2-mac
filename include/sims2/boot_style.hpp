#pragma once

#include "macky/boot_screen.hpp"
#include "sims2/boot_art.hpp"

namespace sims2 {

/**
 * With `art` (LoadBootArt), the game's own loading screen. Without it, the drawing below, which needs no game file.
 *
 * Look of The Sims 2 on the generic macky::boot_screen: the plumbob as logo, the "The Sims 2" title
 * and the navy / periwinkle palette the screen has always had. Texts that change (status, detail)
 * are not here: main.cpp translates them with macky::L and passes them in macky::boot_screen::State.
 */
macky::boot_screen::Style MakeBootStyle(std::shared_ptr<const BootArt> art = nullptr);

} // namespace sims2
