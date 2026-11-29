#import <CoreGraphics/CoreGraphics.h>
#import <CoreText/CoreText.h>
#import <Foundation/Foundation.h>
#import <ImageIO/ImageIO.h>

#include "sims2/dbpf.hpp"
#include "sims2/ui_overlay.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace sims2 {

namespace {

constexpr uint32_t kImageType = 0x856DDBACu;
constexpr uint32_t kSplashInstance = 0xEBC1F5EFu; // Base ui.package, 1280x1024 BMP
constexpr int kCols = 5;
constexpr int kRows = 3;
constexpr int kTiles = kCols * kRows;
// Fixed scattered order in which tiles clear (rank -> tile index, row-major from top-left).
constexpr int kRevealOrder[kTiles] = {7, 2, 11, 4, 13, 0, 9, 5, 14, 1, 10, 6, 3, 12, 8};

CGImageRef g_mosaic = nullptr;        // decoded picture from the user's ui.package
CGImageRef g_mosaic_scaled = nullptr; // g_mosaic aspect-filled to the last render size
uint32_t g_scaled_w = 0;
uint32_t g_scaled_h = 0;

CGImageRef DecodeImage(const std::vector<uint8_t>& bytes) {
    if (bytes.size() < 18) return nullptr;
    CFDataRef data = CFDataCreate(nullptr, bytes.data(), static_cast<CFIndex>(bytes.size()));
    const uint8_t* b = bytes.data();
    const bool known_magic = (b[0] == 0xFF && b[1] == 0xD8) || (b[0] == 'B' && b[1] == 'M') ||
                             (b[1] == 'P' && b[2] == 'N' && b[3] == 'G');
    // TGA has no magic number: give ImageIO the type hint so it doesn't have to guess.
    NSDictionary* opts = known_magic ? @{} : @{(__bridge NSString*)kCGImageSourceTypeIdentifierHint: @"com.truevision.tga-image"};
    CGImageSourceRef src = CGImageSourceCreateWithData(data, (__bridge CFDictionaryRef)opts);
    CFRelease(data);
    if (!src) return nullptr;

    CGImageRef img = CGImageSourceGetCount(src) > 0 ? CGImageSourceCreateImageAtIndex(src, 0, nullptr) : nullptr;
    CFRelease(src);
    return img;
}

// One line of text in the overlay's font, ready to measure and draw (caller releases it).
CTLineRef MakeTextLine(const std::string& text, CGFloat font_size, bool bold,
                       CGFloat r, CGFloat g, CGFloat b, CGFloat a) {
    NSString* str = text.empty() ? nil : [NSString stringWithUTF8String:text.c_str()];
    if (!str) return nullptr;
    CTFontRef font = CTFontCreateWithName(bold ? CFSTR("HelveticaNeue-Bold") : CFSTR("HelveticaNeue"), font_size, nullptr);
    CGColorRef color = CGColorCreateGenericRGB(r, g, b, a);
    NSDictionary* attrs = @{
        (__bridge NSString*)kCTFontAttributeName: (__bridge id)font,
        (__bridge NSString*)kCTForegroundColorAttributeName: (__bridge id)color,
    };
    NSAttributedString* attr_str = [[NSAttributedString alloc] initWithString:str attributes:attrs];
    CTLineRef line = CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)attr_str);
    CGColorRelease(color);
    CFRelease(font);
    return line;
}

CGFloat LineWidth(CTLineRef line) {
    return line ? CTLineGetTypographicBounds(line, nullptr, nullptr, nullptr) : 0.0;
}

// Draws `line` anchored at x (align 0 = left edge, 1 = right edge). When it is wider than
// max_width it is shortened with an ellipsis (the Core Text side of NSLineBreakByTruncating*),
// so it never runs past its slot.
void DrawLineFitted(CGContextRef ctx, CTLineRef line, CGFloat x, CGFloat baseline_y, CGFloat align,
                    CGFloat max_width, CTLineTruncationType truncation) {
    if (!line || max_width <= 0.0) return;
    CTLineRef fitted = line;
    if (LineWidth(line) > max_width) {
        CFArrayRef runs = CTLineGetGlyphRuns(line);
        CFDictionaryRef attrs = CFArrayGetCount(runs) > 0
                                    ? CTRunGetAttributes(static_cast<CTRunRef>(CFArrayGetValueAtIndex(runs, 0)))
                                    : nullptr;
        CFAttributedStringRef token_str = CFAttributedStringCreate(nullptr, (__bridge CFStringRef)@"\u2026", attrs);
        CTLineRef token = CTLineCreateWithAttributedString(token_str);
        CFRelease(token_str);
        fitted = CTLineCreateTruncatedLine(line, max_width, truncation, token);
        CFRelease(token);
        if (!fitted) return; // not even the ellipsis fits
    }
    CGContextSetTextPosition(ctx, x - LineWidth(fitted) * align, baseline_y);
    CTLineDraw(fitted, ctx);
    if (fitted != line) CFRelease(fitted);
}

void DrawPlumbob(CGContextRef ctx, CGFloat cx, CGFloat cy, CGFloat w, CGFloat h) {
    const CGFloat mid_w = w * 0.5, inner_w = w * 0.19, inner_h = h * 0.14 * 0.3;
    const CGPoint top{cx, cy + h * 0.5}, bot{cx, cy - h * 0.5};
    const CGPoint left{cx - mid_w, cy}, right{cx + mid_w, cy};
    const CGPoint in_l{cx - inner_w, cy + inner_h}, in_r{cx + inner_w, cy + inner_h};
    auto tri = [&](CGPoint p0, CGPoint p1, CGPoint p2, CGFloat r, CGFloat g, CGFloat b) {
        CGContextBeginPath(ctx);
        CGContextMoveToPoint(ctx, p0.x, p0.y);
        CGContextAddLineToPoint(ctx, p1.x, p1.y);
        CGContextAddLineToPoint(ctx, p2.x, p2.y);
        CGContextClosePath(ctx);
        CGContextSetRGBFillColor(ctx, r, g, b, 1.0);
        CGContextFillPath(ctx);
    };
    tri(top, left, in_l, 0.55, 1.00, 0.62);
    tri(top, in_l, in_r, 0.25, 0.92, 0.42);
    tri(top, in_r, right, 0.12, 0.72, 0.28);
    tri(bot, left, in_l, 0.16, 0.76, 0.32);
    tri(bot, in_l, in_r, 0.08, 0.58, 0.22);
    tri(bot, in_r, right, 0.04, 0.40, 0.15);
}

// Draws g_mosaic aspect-filled (cropped, centered) into the frame, cached per render size.
void DrawMosaicPicture(CGContextRef ctx, CGColorSpaceRef cs, uint32_t width, uint32_t height) {
    if (!g_mosaic_scaled || g_scaled_w != width || g_scaled_h != height) {
        if (g_mosaic_scaled) CGImageRelease(g_mosaic_scaled);
        g_mosaic_scaled = nullptr;
        CGContextRef sc = CGBitmapContextCreate(nullptr, width, height, 8, 0, cs,
                                                kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst);
        if (!sc) return;
        const CGFloat iw = CGImageGetWidth(g_mosaic), ih = CGImageGetHeight(g_mosaic);
        const CGFloat s = std::max(width / iw, height / ih);
        CGContextSetInterpolationQuality(sc, kCGInterpolationHigh);
        CGContextDrawImage(sc, CGRectMake((width - iw * s) * 0.5, (height - ih * s) * 0.5, iw * s, ih * s), g_mosaic);
        g_mosaic_scaled = CGBitmapContextCreateImage(sc);
        CGContextRelease(sc);
        g_scaled_w = width;
        g_scaled_h = height;
    }
    if (g_mosaic_scaled) CGContextDrawImage(ctx, CGRectMake(0, 0, width, height), g_mosaic_scaled);
}

// Fallback when no ui.package is available: quiet blue/teal tiles with the plumbob in the middle.
void DrawProceduralPicture(CGContextRef ctx, CGFloat width, CGFloat height) {
    const CGFloat tw = width / kCols, th = height / kRows;
    for (int i = 0; i < kTiles; ++i) {
        const int c = i % kCols, r = i / kCols;
        const CGFloat k = 0.5 + 0.5 * std::sin(i * 2.399); // golden-angle variation
        CGContextSetRGBFillColor(ctx, 0.06 + 0.06 * k, 0.16 + 0.10 * k, 0.32 + 0.12 * (1.0 - k), 1.0);
        CGContextFillRect(ctx, CGRectMake(c * tw, height - (r + 1) * th, tw, th));
    }
    DrawPlumbob(ctx, width * 0.5, height * 0.45, height * 0.17, height * 0.30);
}

void DrawTopBar(CGContextRef ctx, CGFloat width, CGFloat height, const BootScreenState& state) {
    const CGFloat strip_h = 76.0, margin = 32.0;
    CGContextSetRGBFillColor(ctx, 0.03, 0.03, 0.10, 0.78);
    CGContextFillRect(ctx, CGRectMake(0, height - strip_h, width, strip_h));

    const CGFloat bar_h = 8.0, bar_y = height - 22.0 - bar_h, bar_w = width - margin * 2.0;
    CGPathRef track = CGPathCreateWithRoundedRect(CGRectMake(margin, bar_y, bar_w, bar_h), bar_h * 0.5, bar_h * 0.5, nullptr);
    CGContextAddPath(ctx, track);
    CGContextSetRGBFillColor(ctx, 1.0, 1.0, 1.0, 0.14);
    CGContextFillPath(ctx);
    CGPathRelease(track);

    const CGFloat fill_w = bar_w * std::clamp(state.progress, 0.0f, 1.0f);
    if (fill_w >= bar_h) {
        CGPathRef fill = CGPathCreateWithRoundedRect(CGRectMake(margin, bar_y, fill_w, bar_h), bar_h * 0.5, bar_h * 0.5, nullptr);
        CGContextAddPath(ctx, fill);
        const CGFloat glow = 0.12 * state.pulse;
        CGContextSetRGBFillColor(ctx, 0.30 + glow, 0.86 + glow, 0.38 + glow, 1.0);
        CGContextFillPath(ctx);
        CGPathRelease(fill);
    }

    // Status (left) and detail (right) share one row. When both don't fit, the detail keeps
    // its natural width up to 40 % of the row and the status gets the rest, each ellipsized
    // inside its own slot so they never overlap.
    const CGFloat text_y = height - strip_h + 16.0, gap = 24.0;
    const CGFloat row_w = std::max<CGFloat>(0.0, width - margin * 2.0 - gap);
    CTLineRef status = MakeTextLine(state.status, 17.0, true, 1.0, 1.0, 1.0, 0.96);
    CTLineRef detail = MakeTextLine(state.detail, 13.0, false, 0.78, 0.80, 0.95, 0.85);
    const CGFloat status_w = LineWidth(status), detail_w = LineWidth(detail);
    CGFloat detail_slot = detail_w, status_slot = status_w;
    if (status_w + detail_w > row_w) {
        detail_slot = std::min(detail_w, std::max(row_w - status_w, row_w * 0.40));
        status_slot = row_w - detail_slot;
    }
    DrawLineFitted(ctx, status, margin, text_y, 0.0, status_slot, kCTLineTruncationEnd);
    // Details are mostly paths: keep both ends ("/Users/…/The Sims 2").
    DrawLineFitted(ctx, detail, width - margin, text_y, 1.0, detail_slot, kCTLineTruncationMiddle);
    if (status) CFRelease(status);
    if (detail) CFRelease(detail);
}

} // namespace

bool LoadBootMosaicFromPackage(const std::string& ui_package_path, std::string* out_info) {
    DbpfArchive archive;
    if (ui_package_path.empty() || !archive.Open(ui_package_path)) {
        if (out_info) *out_info = "ui.package no encontrado";
        return false;
    }

    std::vector<uint8_t> bytes;
    CGImageRef chosen = nullptr;
    for (const auto& e : archive.Entries()) {
        if (e.type_id == kImageType && e.instance_id == kSplashInstance && archive.ReadEntryDecompressed(e, bytes)) {
            chosen = DecodeImage(bytes);
            break;
        }
    }
    if (!chosen) {
        if (out_info) *out_info = "ui.package sin la imagen 0xEBC1F5EF";
        return false;
    }

    if (g_mosaic) CGImageRelease(g_mosaic);
    if (g_mosaic_scaled) CGImageRelease(g_mosaic_scaled);
    g_mosaic = chosen;
    g_mosaic_scaled = nullptr;
    if (out_info) {
        char buf[96];
        std::snprintf(buf, sizeof(buf), "0x%08X · %zux%zu", kSplashInstance, CGImageGetWidth(chosen), CGImageGetHeight(chosen));
        *out_info = buf;
    }
    return true;
}

void RenderBootScreenBgra(
    uint32_t width,
    uint32_t height,
    const BootScreenState& state,
    void* out_bgra_pixels,
    uint32_t pitch_bytes) {
    if (!out_bgra_pixels || width == 0 || height == 0) {
        return;
    }

    @autoreleasepool {
        CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
        CGContextRef ctx = CGBitmapContextCreate(out_bgra_pixels, width, height, 8, pitch_bytes, cs,
                                                 kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst);
        if (!ctx) {
            CGColorSpaceRelease(cs);
            return;
        }
        const CGFloat W = width, H = height;
        CGContextSetRGBFillColor(ctx, 0.0, 0.0, 0.0, 1.0);
        CGContextFillRect(ctx, CGRectMake(0, 0, W, H));

        if (g_mosaic) {
            DrawMosaicPicture(ctx, cs, width, height);
        } else {
            DrawProceduralPicture(ctx, W, H);
        }

        // Each tile owns an equal slice of progress; inside it the indigo tint fades out.
        const float p = std::clamp(state.progress, 0.0f, 1.0f);
        const CGFloat tw = W / kCols, th = H / kRows;
        bool next_marked = false;
        for (int rank = 0; rank < kTiles; ++rank) {
            const int i = kRevealOrder[rank];
            const float clear = std::clamp(p * kTiles - rank, 0.0f, 1.0f);
            const CGRect rect = CGRectMake((i % kCols) * tw, H - (i / kCols + 1) * th, tw, th);
            if (clear < 1.0f) {
                CGContextSetRGBFillColor(ctx, 0.17, 0.10, 0.42, 0.82 * (1.0f - clear));
                CGContextFillRect(ctx, rect);
                if (!next_marked) {
                    CGContextSetRGBFillColor(ctx, 0.75, 0.70, 1.0, 0.16 * state.pulse);
                    CGContextFillRect(ctx, rect);
                    next_marked = true;
                }
            }
        }

        // Grout lines between tiles.
        CGContextSetRGBStrokeColor(ctx, 0.0, 0.0, 0.0, 0.55);
        CGContextSetLineWidth(ctx, 3.0);
        for (int c = 1; c < kCols; ++c) {
            CGContextMoveToPoint(ctx, c * tw, 0);
            CGContextAddLineToPoint(ctx, c * tw, H);
        }
        for (int r = 1; r < kRows; ++r) {
            CGContextMoveToPoint(ctx, 0, r * th);
            CGContextAddLineToPoint(ctx, W, r * th);
        }
        CGContextStrokePath(ctx);

        DrawTopBar(ctx, W, H, state);

        CGContextRelease(ctx);
        CGColorSpaceRelease(cs);
    }
}

} // namespace sims2
