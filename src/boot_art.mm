// Reads the original loading screen of The Sims 2 from the player's copy (TSData/Res/UI/ui.package).
#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#import <ImageIO/ImageIO.h>

#include "sims2/boot_art.hpp"

#include "macky/formats/dbpf.hpp"

#include <algorithm>

namespace sims2 {
namespace {

constexpr uint32_t kImageType = 0x856DDBAC, kUiGroup = 0x499DB772;
constexpr uint32_t kPlate = 0xCCC9AF80, kLogo = 0x8CBB9323;

bool Decode(const std::vector<uint8_t>& bytes, BootImage& out) {
    @autoreleasepool {
        NSData* data = [NSData dataWithBytes:bytes.data() length:bytes.size()];
        CGImageSourceRef src = CGImageSourceCreateWithData((__bridge CFDataRef)data, nullptr);
        CGImageRef img = src ? CGImageSourceCreateImageAtIndex(src, 0, nullptr) : nullptr;
        if (src) CFRelease(src);
        if (!img) return false;
        const size_t w = CGImageGetWidth(img), h = CGImageGetHeight(img);
        bool ok = w > 0 && h > 0 && w <= 8192 && h <= 8192;
        if (ok) {
            out.width = static_cast<uint32_t>(w);
            out.height = static_cast<uint32_t>(h);
            out.pixels.assign(w * h, 0);
            CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
            CGContextRef ctx = CGBitmapContextCreate(out.pixels.data(), w, h, 8, w * 4, cs, kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst);
            ok = ctx != nullptr;
            if (ctx) {
                CGContextDrawImage(ctx, CGRectMake(0, 0, w, h), img);
                CGContextRelease(ctx);
            }
            CGColorSpaceRelease(cs);
        }
        CGImageRelease(img);
        return ok;
    }
}

// Logos sit in a square with wide empty margins that differ per pack.
void CropToVisible(BootImage& img) {
    uint32_t x0 = img.width, y0 = img.height, x1 = 0, y1 = 0;
    for (uint32_t y = 0; y < img.height; ++y) {
        for (uint32_t x = 0; x < img.width; ++x) {
            if ((img.pixels[static_cast<size_t>(y) * img.width + x] >> 24) < 24) continue;
            x0 = std::min(x0, x), x1 = std::max(x1, x + 1);
            y0 = std::min(y0, y), y1 = std::max(y1, y + 1);
        }
    }
    if (x1 <= x0 || y1 <= y0) {
        img = {};
        return;
    }
    BootImage out{x1 - x0, y1 - y0, {}};
    out.pixels.reserve(static_cast<size_t>(out.width) * out.height);
    for (uint32_t y = y0; y < y1; ++y) {
        const auto row = img.pixels.begin() + static_cast<ptrdiff_t>(static_cast<size_t>(y) * img.width);
        out.pixels.insert(out.pixels.end(), row + x0, row + x1);
    }
    img = std::move(out);
}

} // namespace

std::shared_ptr<const BootArt> LoadBootArt(const std::string& game_root) {
    if (game_root.empty()) return nullptr;
    auto art = std::make_shared<BootArt>();
    // The pack whose exe runs first (its logo is the one the game shows), then the base game, which has the plate.
    for (const char* pack : {"Fun with Pets/SP9", "EP9", "Double Deluxe/Base", "Base"}) {
        macky::formats::DbpfArchive ui;
        if (!ui.OpenHostFile(game_root + "/" + pack + "/TSData/Res/UI/ui.package")) continue;
        for (const auto& e : ui.Entries()) {
            if (e.type_id != kImageType || e.group_id != kUiGroup) continue;
            BootImage* into = e.instance_id == kPlate && art->plate.pixels.empty()  ? &art->plate
                              : e.instance_id == kLogo && art->logo.pixels.empty() ? &art->logo
                                                                                   : nullptr;
            std::vector<uint8_t> bytes;
            if (into && ui.ReadEntryDecompressed(e, bytes) && !Decode(bytes, *into)) *into = {};
        }
        if (!art->plate.pixels.empty() && !art->logo.pixels.empty()) break;
    }
    // The layout is measured on this plate; another size would put every tile in the wrong place.
    if (art->plate.width != 1300 || art->plate.height != 980) return nullptr;
    CropToVisible(art->logo);
    return art;
}

} // namespace sims2
