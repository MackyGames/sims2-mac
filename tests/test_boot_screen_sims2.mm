// The Sims 2 boot screen (macky::boot_screen::Render with sims2::MakeBootStyle) must be pixel-identical
// to the renderer sims2-mac had before moving to the core (tests/reference). Also writes side-by-side
// PNGs (old | new) to the folder given as argv[1] for a visual check (ctest passes none: it writes nothing),
// e.g. test_boot_screen_sims2 docs/capturas/pantalla-carga (that folder is git-ignored).
#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#import <ImageIO/ImageIO.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include "sims2/boot_style.hpp"
#include "ui_overlay_ref.hpp"

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kBaseW = 640, kBaseH = 400;

struct Case {
    const char* name;
    float progress, pulse;
    std::string detail;
    float scale;
};

void WritePng(const std::string& path, const std::vector<uint32_t>& px, uint32_t w, uint32_t h) {
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate(const_cast<uint32_t*>(px.data()), w, h, 8, w * 4, cs,
                                             kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst);
    CGImageRef img = CGBitmapContextCreateImage(ctx);
    NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:path.c_str()]];
    CGImageDestinationRef dst = CGImageDestinationCreateWithURL((__bridge CFURLRef)url, (__bridge CFStringRef)UTTypePNG.identifier, 1, nullptr);
    if (dst) {
        CGImageDestinationAddImage(dst, img, nullptr);
        if (!CGImageDestinationFinalize(dst)) std::fprintf(stderr, "could not write %s\n", path.c_str());
        CFRelease(dst);
    } else {
        std::fprintf(stderr, "could not create %s\n", path.c_str());
    }
    CGImageRelease(img);
    CGContextRelease(ctx);
    CGColorSpaceRelease(cs);
}

} // namespace

int main(int argc, char** argv) {
    const std::string out_dir = argc > 1 ? argv[1] : std::string();
    const std::string long_path = "/Users/someone/Library/Application Support/MackyGames/TheSims2/shader_cache/very/long/folder/name/that/does/not/fit/Materials.package";
    const std::vector<Case> cases = {
        {"p000_pulso0_1x", 0.0f, 0.0f, "", 1.0f},
        {"p037_pulso0_1x", 0.37f, 0.0f, "Materials.package", 1.0f},
        {"p037_pulso06_1x", 0.37f, 0.6f, "Materials.package", 1.0f},
        {"p100_pulso0_1x", 1.0f, 0.0f, "", 1.0f},
        {"p037_pulso06_ruta_larga_1x", 0.37f, 0.6f, long_path, 1.0f},
        {"p000_pulso0_2x", 0.0f, 0.0f, "", 2.0f},
        {"p037_pulso06_2x", 0.37f, 0.6f, "Materials.package", 2.0f},
        {"p100_pulso06_2x", 1.0f, 0.6f, "", 2.0f},
        {"p037_pulso06_ruta_larga_2x", 0.37f, 0.6f, long_path, 2.0f},
    };
    const macky::boot_screen::Style style = sims2::MakeBootStyle();
    int failures = 0;
    for (const Case& c : cases) {
        const uint32_t w = static_cast<uint32_t>(kBaseW * c.scale), h = static_cast<uint32_t>(kBaseH * c.scale);
        std::vector<uint32_t> old_px(static_cast<size_t>(w) * h, 0), new_px(old_px);
        sims2_ref::BootScreenState old_state;
        old_state.status = "Compilando shaders";
        old_state.detail = c.detail;
        old_state.progress = c.progress;
        old_state.pulse = c.pulse;
        sims2_ref::RenderBootScreenBgra(w, h, old_state, old_px.data(), w * 4, c.scale);

        macky::boot_screen::State st{"Compilando shaders", c.detail, c.progress, c.pulse};
        macky::boot_screen::Render(style, st, w, h, new_px.data(), w * 4, c.scale);

        size_t diff = 0;
        for (size_t i = 0; i < old_px.size(); ++i) diff += old_px[i] != new_px[i];
        bool opaque = true;
        for (uint32_t p : old_px) opaque = opaque && (p >> 24) == 0xFF;
        std::printf("[boot_screen_sims2] %-30s %ux%u  different pixels: %zu\n", c.name, w, h, diff);
        if (diff != 0 || !opaque) ++failures;

        // Side by side: old on the left, new on the right (same size).
        std::vector<uint32_t> both(static_cast<size_t>(w) * 2 * h);
        for (uint32_t y = 0; y < h; ++y) {
            for (uint32_t x = 0; x < w; ++x) {
                both[static_cast<size_t>(y) * w * 2 + x] = old_px[static_cast<size_t>(y) * w + x];
                both[static_cast<size_t>(y) * w * 2 + w + x] = new_px[static_cast<size_t>(y) * w + x];
            }
        }
        {
            if (!out_dir.empty()) WritePng(out_dir + "/" + c.name + "_viejo-izq_nuevo-der.png", both, w * 2, h);
        }
    }
    assert(failures == 0);
    std::cout << "[test_boot_screen_sims2] The Sims 2 boot screen is pixel-identical to the original.\n";
    return failures == 0 ? 0 : 1;
}
