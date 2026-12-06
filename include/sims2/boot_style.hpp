#pragma once

#include "macky/boot_screen.hpp"

namespace sims2 {

/**
 * Look of The Sims 2 on the generic macky::boot_screen: the plumbob as logo, the "The Sims 2" title
 * and the navy / periwinkle palette the screen has always had. Texts that change (status, detail)
 * are not here: main.cpp translates them with macky::L and passes them in macky::boot_screen::State.
 */
macky::boot_screen::Style MakeBootStyle();

} // namespace sims2
