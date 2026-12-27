// The Sims 2 loading screen, exactly as sims2-mac drew it before moving to the generic core renderer
// (ui_overlay.mm up to 4a67ffe^). Plugged in through macky::boot_screen::Style::render.
#import <AppKit/AppKit.h>
#import <CoreGraphics/CoreGraphics.h>
#import <CoreText/CoreText.h>
#import <Foundation/Foundation.h>

#include "sims2/boot_screen_sims2.hpp"

#include <algorithm>
#include <cmath>

namespace sims2 {

namespace {

constexpr int kCols = 7;
constexpr int kRows = 5;
constexpr int kTiles = kCols * kRows;

void AddRoundedRect(CGContextRef ctx, CGRect rect, CGFloat radius) {
    CGPathRef path = CGPathCreateWithRoundedRect(rect, radius, radius, nullptr);
    CGContextAddPath(ctx, path);
    CGPathRelease(path);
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

// Draws `line` anchored at x (align 0 = left edge, 0.5 = centered, 1 = right edge). When it is
// wider than max_width it is shortened with an ellipsis (the Core Text side of
// NSLineBreakByTruncating*), so it never runs past its slot.
void DrawLineFitted(CGContextRef ctx, CTLineRef line, CGFloat x, CGFloat baseline_y, CGFloat align,
                    CGFloat max_width, CTLineTruncationType truncation) {
    if (!line || max_width <= 0.0) return;
    CTLineRef fitted = line;
    if (LineWidth(line) > max_width) {
        CFArrayRef runs = CTLineGetGlyphRuns(line);
        CFDictionaryRef attrs = CFArrayGetCount(runs) > 0
                                    ? CTRunGetAttributes(static_cast<CTRunRef>(CFArrayGetValueAtIndex(runs, 0)))
                                    : nullptr;
        CFAttributedStringRef token_str = CFAttributedStringCreate(nullptr, (__bridge CFStringRef)@"…", attrs);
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

void DrawCenteredText(CGContextRef ctx, const std::string& text, CGFloat cx, CGFloat baseline_y,
                      CGFloat max_width, CTLineTruncationType truncation, CGFloat font_size, bool bold,
                      CGFloat r, CGFloat g, CGFloat b, CGFloat a) {
    CTLineRef line = MakeTextLine(text, font_size, bold, r, g, b, a);
    DrawLineFitted(ctx, line, cx, baseline_y, 0.5, max_width, truncation);
    if (line) CFRelease(line);
}

void DrawPlumbob(CGContextRef ctx, CGFloat cx, CGFloat cy, CGFloat w, CGFloat h, CGFloat s) {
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

    CGContextBeginPath(ctx);
    CGContextMoveToPoint(ctx, top.x, top.y);
    CGContextAddLineToPoint(ctx, right.x, right.y);
    CGContextAddLineToPoint(ctx, bot.x, bot.y);
    CGContextAddLineToPoint(ctx, left.x, left.y);
    CGContextClosePath(ctx);
    CGContextSetRGBStrokeColor(ctx, 0.75, 1.0, 0.80, 0.65);
    CGContextSetLineWidth(ctx, 1.5 * s);
    CGContextStrokePath(ctx);
}

// Deep navy vertical gradient with a soft radial lift behind the grid.
void DrawBackground(CGContextRef ctx, CGColorSpaceRef cs, CGFloat W, CGFloat H) {
    const CGFloat locs[3] = {0.0, 0.55, 1.0};
    const CGFloat cols[12] = {
        0.03, 0.08, 0.20, 1.0,
        0.08, 0.22, 0.48, 1.0,
        0.04, 0.11, 0.27, 1.0,
    };
    CGGradientRef grad = CGGradientCreateWithColorComponents(cs, cols, locs, 3);
    CGContextDrawLinearGradient(ctx, grad, CGPointMake(0, 0), CGPointMake(0, H), 0);
    CGGradientRelease(grad);

    const CGFloat rlocs[2] = {0.0, 1.0};
    const CGFloat rcols[8] = {
        0.30, 0.42, 0.85, 0.22,
        0.30, 0.42, 0.85, 0.0,
    };
    CGGradientRef glow = CGGradientCreateWithColorComponents(cs, rcols, rlocs, 2);
    CGContextDrawRadialGradient(ctx, glow, CGPointMake(W * 0.5, H * 0.5), 0, CGPointMake(W * 0.5, H * 0.5),
                                std::max(W, H) * 0.55, 0);
    CGGradientRelease(glow);
}

// Thin glass pill; the fill goes pale green -> pale cyan.
void DrawProgressBar(CGContextRef ctx, CGColorSpaceRef cs, CGRect track, float progress, float pulse, CGFloat s) {
    const CGFloat r = track.size.height * 0.5;
    AddRoundedRect(ctx, track, r);
    CGContextSetRGBFillColor(ctx, 1.0, 1.0, 1.0, 0.10);
    CGContextFillPath(ctx);

    const CGFloat fill_w = track.size.width * std::clamp(progress, 0.0f, 1.0f);
    if (fill_w >= track.size.height) {
        const CGRect fill = CGRectMake(track.origin.x, track.origin.y, fill_w, track.size.height);
        CGContextSaveGState(ctx);
        AddRoundedRect(ctx, fill, r);
        CGContextClip(ctx);
        const CGFloat glow = 0.06 * pulse;
        const CGFloat locs[2] = {0.0, 1.0};
        const CGFloat cols[8] = {
            0.80 + glow, 0.95, 0.68 + glow, 0.95,
            0.62 + glow, 0.93, 0.92,        0.95,
        };
        CGGradientRef grad = CGGradientCreateWithColorComponents(cs, cols, locs, 2);
        CGContextDrawLinearGradient(ctx, grad, fill.origin, CGPointMake(CGRectGetMaxX(track), fill.origin.y), 0);
        CGGradientRelease(grad);
        // Glossy top half.
        CGContextSetRGBFillColor(ctx, 1.0, 1.0, 1.0, 0.22);
        CGContextFillRect(ctx, CGRectMake(fill.origin.x, CGRectGetMidY(fill), fill_w, track.size.height * 0.5));
        CGContextRestoreGState(ctx);
    }

    AddRoundedRect(ctx, CGRectInset(track, 0.5 * s, 0.5 * s), r);
    CGContextSetRGBStrokeColor(ctx, 210.0 / 255, 215.0 / 255, 1.0, 0.30);
    CGContextSetLineWidth(ctx, 1.0 * s);
    CGContextStrokePath(ctx);
}

} // namespace

void RenderSims2BootScreen(const macky::boot_screen::RenderTarget& target,
                           const macky::boot_screen::State& state) {
    const uint32_t width = target.width, height = target.height, pitch_bytes = target.pitch_bytes;
    void* out_bgra_pixels = target.pixels;
    const float scale = target.scale;
    if (!out_bgra_pixels || width == 0 || height == 0) {
        return;
    }
    const CGFloat s = (std::isfinite(scale) && scale > 0.0f) ? scale : 1.0;

    @autoreleasepool {
        CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
        CGContextRef ctx = CGBitmapContextCreate(out_bgra_pixels, width, height, 8, pitch_bytes, cs,
                                                 kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst);
        if (!ctx) {
            CGColorSpaceRelease(cs);
            return;
        }
        const CGFloat W = width, H = height; // pixels; Core Graphics origin is bottom-left
        DrawBackground(ctx, cs, W, H);

        // Layout, top to bottom: bar, grid, status, detail. Point sizes times `s`.
        const CGFloat gap = 5.0 * s, radius = 7.0 * s;
        const CGFloat bar_h = 8.0 * s, bar_gap = 14.0 * s;
        const CGFloat status_size = 17.0 * s, detail_size = 13.0 * s;
        const CGFloat text_block = 22.0 * s + status_size + 8.0 * s + detail_size;
        const CGFloat chrome = bar_h + bar_gap + text_block;
        const CGFloat grid_h_max = std::max<CGFloat>(H * 0.62, 1.0);
        const CGFloat tile_by_h = (std::min(grid_h_max, H - chrome - 32.0 * s) - gap * (kRows - 1)) / kRows;
        const CGFloat tile_by_w = (W * 0.84 - gap * (kCols - 1)) / kCols;
        const CGFloat tile = std::max<CGFloat>(4.0, std::min(tile_by_h, tile_by_w));
        const CGFloat grid_w = tile * kCols + gap * (kCols - 1);
        const CGFloat grid_h = tile * kRows + gap * (kRows - 1);
        const CGFloat block_h = chrome + grid_h;
        const CGFloat block_top = H - (H - block_h) * 0.5; // y of the bar's top edge
        const CGFloat gx = (W - grid_w) * 0.5;
        const CGFloat grid_top = block_top - bar_h - bar_gap;
        const CGFloat gy = grid_top - grid_h; // grid bottom
        const CGFloat cx = W * 0.5, gcy = gy + grid_h * 0.5;

        // Hero behind the tiles: plumbob, title, subtitle.
        DrawPlumbob(ctx, cx, gcy + grid_h * 0.19, grid_h * 0.15, grid_h * 0.27, s);
        DrawCenteredText(ctx, "The Sims 2", cx, gcy - grid_h * 0.10, grid_w * 0.9, kCTLineTruncationEnd,
                         grid_h * 0.11, true, 1.0, 1.0, 1.0, 1.0);
        DrawCenteredText(ctx, "MackyGames · Apple Silicon Metal", cx, gcy - grid_h * 0.19, grid_w * 0.9,
                         kCTLineTruncationEnd, grid_h * 0.045, false, 0.62, 0.82, 1.0, 0.90);

        // Tiles: each owns an equal slice of progress, row-major from the top-left. Inside its
        // slice the periwinkle veil fades out; the tile being filled glows cream.
        const float p = std::clamp(state.progress, 0.0f, 1.0f);
        const float pulse = std::clamp(state.pulse, 0.0f, 1.0f);
        CGContextSetLineWidth(ctx, 1.0 * s);
        for (int i = 0; i < kTiles; ++i) {
            const int c = i % kCols, r = i / kCols;
            const CGRect rect = CGRectMake(gx + c * (tile + gap), grid_top - (r + 1) * tile - r * gap, tile, tile);
            const float clear = std::clamp(p * kTiles - i, 0.0f, 1.0f);
            if (clear < 1.0f) {
                AddRoundedRect(ctx, rect, radius);
                CGContextSetRGBFillColor(ctx, 115.0 / 255, 118.0 / 255, 198.0 / 255, 0.32 * (1.0f - clear));
                CGContextFillPath(ctx);
                const bool active = p * kTiles >= i && p < 1.0f;
                if (active) {
                    AddRoundedRect(ctx, rect, radius);
                    CGContextSetRGBFillColor(ctx, 245.0 / 255, 248.0 / 255, 220.0 / 255, 0.35 * (0.8 + 0.2 * pulse));
                    CGContextFillPath(ctx);
                }
            }
            AddRoundedRect(ctx, CGRectInset(rect, 0.5 * s, 0.5 * s), radius);
            CGContextSetRGBStrokeColor(ctx, 210.0 / 255, 215.0 / 255, 1.0, 0.22);
            CGContextStrokePath(ctx);
        }

        // One pill per stage of the bar; a running stage without a count glows with the pulse.
        const CGRect track = CGRectMake(gx, block_top - bar_h, grid_w, bar_h);
        if (state.stages.empty()) DrawProgressBar(ctx, cs, track, p, pulse, s);
        for (const auto& v : state.stages) {
            const CGFloat x0 = gx + grid_w * v.start, w = std::max<CGFloat>(grid_w * (v.end - v.start) - (v.end < 1 ? 3.0 * s : 0), bar_h);
            const CGRect r = CGRectMake(x0, track.origin.y, w, bar_h);
            DrawProgressBar(ctx, cs, r, v.fill, pulse, s);
            if (v.state != macky::progress::StageState::Active || v.counted) continue;
            AddRoundedRect(ctx, r, bar_h * 0.5);
            CGContextSetRGBFillColor(ctx, 0.80, 0.95, 0.68, state.reduce_motion ? macky::boot_screen::CalmFade(state.time_s) : 0.15 + 0.3 * pulse);
            CGContextFillPath(ctx);
        }

        // Status and detail stack under the grid, each ellipsized to the grid width so they
        // never overlap. Details are mostly paths: keep both ends ("/Users/…/The Sims 2").
        const CGFloat status_y = gy - 22.0 * s - status_size * 0.8;
        const CGFloat detail_y = status_y - 8.0 * s - detail_size;
        DrawCenteredText(ctx, macky::boot_screen::StatusLine(state), cx, status_y, grid_w, kCTLineTruncationEnd,
                         status_size, true, 1.0, 1.0, 1.0, 0.96);
        DrawCenteredText(ctx, state.detail, cx, detail_y, grid_w, kCTLineTruncationMiddle,
                         detail_size, false, 0.72, 0.78, 0.95, 0.85);
        DrawCenteredText(ctx, state.hint, cx, detail_y - 6.0 * s - detail_size, grid_w, kCTLineTruncationEnd,
                         detail_size, false, 0.72, 0.78, 0.95, 0.85);

        CGContextRelease(ctx);
        CGColorSpaceRelease(cs);
    }
}

} // namespace sims2
