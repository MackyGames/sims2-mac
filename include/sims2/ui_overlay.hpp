#pragma once

#include <cstdint>
#include <string>

namespace sims2 {

struct BootScreenState {
    std::string title = "The Sims 2";
    std::string subtitle = "MackyGames · Apple Silicon Metal";
    std::string status = "Iniciando...";
    std::string detail = "";
    float progress = 0.0f; // 0.0 .. 1.0
};

/**
 * Renders a Retina-sharp Sims 2 style loading screen (blue glass theme, faceted plumbob,
 * determinate progress bar, and live status text) into a BGRA8888 pixel buffer.
 */
void RenderBootScreenBgra(
    uint32_t width,
    uint32_t height,
    const BootScreenState& state,
    void* out_bgra_pixels,
    uint32_t pitch_bytes);

} // namespace sims2
