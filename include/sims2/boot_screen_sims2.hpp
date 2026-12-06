#pragma once

#include "macky/boot_screen.hpp"

namespace sims2 {

/**
 * The Sims 2's own loading screen (navy gradient, plumbob, 7x5 tile grid, bar, texts), drawn pixel for
 * pixel as it always was. It is the `Style::render` hook of MakeBootStyle(), so callers keep using
 * macky::boot_screen::Render and State.
 */
void RenderSims2BootScreen(const macky::boot_screen::RenderTarget& target, const macky::boot_screen::State& state);

} // namespace sims2
