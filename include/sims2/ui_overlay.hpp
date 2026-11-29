#pragma once

#include <cstdint>
#include <string>

namespace sims2 {

struct BootScreenState {
    std::string status = "Iniciando...";
    std::string detail = "";
    float progress = 0.0f; // 0.0 .. 1.0: drives the bar and how many mosaic tiles are clear
    float pulse = 0.0f;    // 0.0 .. 1.0: soft glow on the next tile while a long step is running
};

/**
 * Loads the loading-screen mosaic picture from the user's own ui.package (never from the repo).
 * Uses the Base splash picture (type 0x856DDBAC, instance 0xEBC1F5EF, 1280x1024 BMP in
 * Base/TSData/Res/UI/ui.package; expansion ui.package files don't carry it). TGA, BMP, JPEG
 * and PNG are decoded by ImageIO. Returns false (and keeps the procedural fallback) when the
 * package or the picture is missing.
 */
bool LoadBootMosaicFromPackage(const std::string& ui_package_path, std::string* out_info = nullptr);

/**
 * Renders the loading screen (mosaic of tiles that lose their indigo tint one by one as
 * progress advances, top progress bar and live status text) into a BGRA8888 buffer.
 */
void RenderBootScreenBgra(
    uint32_t width,
    uint32_t height,
    const BootScreenState& state,
    void* out_bgra_pixels,
    uint32_t pitch_bytes);

} // namespace sims2
