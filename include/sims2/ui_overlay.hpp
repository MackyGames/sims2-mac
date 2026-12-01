#pragma once

#include <cstdint>
#include <string>

namespace sims2 {

struct BootScreenState {
    std::string status = "";  // set by the caller (sims2.boot.* texts, see locale/)
    std::string detail = "";
    float progress = 0.0f; // 0.0 .. 1.0: drives the bar and how many grid tiles are clear
    float pulse = 0.0f;    // 0.0 .. 1.0: soft glow on the active tile while a long step is running
};

/**
 * Renders the MackyGames loading screen into a BGRA8888 buffer: navy gradient, plumbob,
 * "The Sims 2" title, a 7x5 grid of rounded tiles whose periwinkle tint clears one by one
 * (left to right, top to bottom) as progress advances, a thin progress bar above the grid
 * and status/detail text below it. Nothing is loaded from the game's packages.
 * `width` x `height` are pixels; `scale` is pixels per window point (2.0 on Retina), so
 * text, bar and margins keep the same size in points and render at native resolution.
 */
void RenderBootScreenBgra(
    uint32_t width,
    uint32_t height,
    const BootScreenState& state,
    void* out_bgra_pixels,
    uint32_t pitch_bytes,
    float scale = 1.0f);

// Loads AppIcon.icns from the app bundle onto NSApp.applicationIconImage so the Dock
// always shows the plumbob icon even when LaunchServices caches stale dev bundles.
void ApplyBundleDockIcon();

} // namespace sims2
