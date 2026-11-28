#import <CoreGraphics/CoreGraphics.h>
#import <CoreText/CoreText.h>
#import <Foundation/Foundation.h>

#include "sims2/ui_overlay.hpp"

#include <algorithm>
#include <cstring>

namespace sims2 {

namespace {

void DrawCenteredText(
    CGContextRef ctx,
    const std::string& text,
    CGFloat center_x,
    CGFloat baseline_y,
    CGFloat font_size,
    bool bold,
    CGFloat r, CGFloat g, CGFloat b, CGFloat a) {
    if (text.empty()) return;

    NSString* str = [NSString stringWithUTF8String:text.c_str()];
    if (!str) return;

    NSString* font_name = bold ? @"HelveticaNeue-Bold" : @"HelveticaNeue";
    CTFontRef font = CTFontCreateWithName((__bridge CFStringRef)font_name, font_size, nullptr);
    CGColorRef color = CGColorCreateGenericRGB(r, g, b, a);

    NSDictionary* attrs = @{
        (__bridge NSString*)kCTFontAttributeName: (__bridge id)font,
        (__bridge NSString*)kCTForegroundColorAttributeName: (__bridge id)color,
    };
    NSAttributedString* attr_str = [[NSAttributedString alloc] initWithString:str attributes:attrs];
    CTLineRef line = CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)attr_str);

    CGRect bounds = CTLineGetBoundsWithOptions(line, 0);
    CGContextSetTextPosition(ctx, center_x - bounds.size.width * 0.5, baseline_y);
    CTLineDraw(line, ctx);

    CFRelease(line);
    CGColorRelease(color);
    CFRelease(font);
}

void DrawFacetedPlumbob(CGContextRef ctx, CGFloat cx, CGFloat cy, CGFloat w, CGFloat h) {
    const CGFloat top_y = cy + h * 0.5;
    const CGFloat bot_y = cy - h * 0.5;
    const CGFloat mid_w = w * 0.5;
    const CGFloat inner_w = w * 0.19;
    const CGFloat inner_h = h * 0.14;

    auto fill_tri = [&](CGPoint p0, CGPoint p1, CGPoint p2, CGFloat r, CGFloat g, CGFloat b) {
        CGContextBeginPath(ctx);
        CGContextMoveToPoint(ctx, p0.x, p0.y);
        CGContextAddLineToPoint(ctx, p1.x, p1.y);
        CGContextAddLineToPoint(ctx, p2.x, p2.y);
        CGContextClosePath(ctx);
        CGContextSetRGBFillColor(ctx, r, g, b, 1.0);
        CGContextFillPath(ctx);
    };

    const CGPoint top{cx, top_y};
    const CGPoint bot{cx, bot_y};
    const CGPoint left{cx - mid_w, cy};
    const CGPoint right{cx + mid_w, cy};
    const CGPoint in_l{cx - inner_w, cy + inner_h * 0.3};
    const CGPoint in_r{cx + inner_w, cy + inner_h * 0.3};

    // Upper facets (bright emerald / lime highlights)
    fill_tri(top, left, in_l, 0.55, 1.00, 0.62);
    fill_tri(top, in_l, in_r, 0.25, 0.92, 0.42);
    fill_tri(top, in_r, right, 0.12, 0.72, 0.28);

    // Lower facets (deeper green shadow)
    fill_tri(bot, left, in_l, 0.16, 0.76, 0.32);
    fill_tri(bot, in_l, in_r, 0.08, 0.58, 0.22);
    fill_tri(bot, in_r, right, 0.04, 0.40, 0.15);

    // Subtle crisp outline
    CGContextBeginPath(ctx);
    CGContextMoveToPoint(ctx, top.x, top.y);
    CGContextAddLineToPoint(ctx, right.x, right.y);
    CGContextAddLineToPoint(ctx, bot.x, bot.y);
    CGContextAddLineToPoint(ctx, left.x, left.y);
    CGContextClosePath(ctx);
    CGContextSetRGBStrokeColor(ctx, 0.75, 1.0, 0.80, 0.65);
    CGContextSetLineWidth(ctx, 2.0);
    CGContextStrokePath(ctx);
}

void DrawSims2ProgressBar(CGContextRef ctx, CGFloat cx, CGFloat y, CGFloat width, CGFloat height, float progress) {
    const float clamped = std::clamp(progress, 0.0f, 1.0f);
    const CGFloat x = cx - width * 0.5;
    const CGFloat radius = height * 0.5;

    auto add_rounded_rect = [&](CGRect rect, CGFloat r) {
        CGPathRef path = CGPathCreateWithRoundedRect(rect, r, r, nullptr);
        CGContextAddPath(ctx, path);
        CGPathRelease(path);
    };

    // Outer glass track
    CGRect track_rect = CGRectMake(x, y, width, height);
    add_rounded_rect(track_rect, radius);
    CGContextSetRGBFillColor(ctx, 0.04, 0.10, 0.24, 0.90);
    CGContextFillPath(ctx);

    // Track border (Sims 2 signature cyan-blue)
    add_rounded_rect(track_rect, radius);
    CGContextSetRGBStrokeColor(ctx, 0.35, 0.72, 1.0, 0.85);
    CGContextSetLineWidth(ctx, 2.5);
    CGContextStrokePath(ctx);

    // Determinate fill bar
    const CGFloat pad = 4.0;
    const CGFloat inner_w = (width - pad * 2.0) * clamped;
    if (inner_w > 4.0) {
        CGRect fill_rect = CGRectMake(x + pad, y + pad, inner_w, height - pad * 2.0);
        CGContextSaveGState(ctx);
        add_rounded_rect(fill_rect, (height - pad * 2.0) * 0.5);
        CGContextClip(ctx);

        CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
        const CGFloat locs[2] = {0.0, 1.0};
        const CGFloat cols[8] = {
            0.15, 0.85, 0.52, 1.0, // emerald-cyan
            0.22, 0.68, 1.00, 1.0  // sims 2 bright blue
        };
        CGGradientRef grad = CGGradientCreateWithColorComponents(cs, cols, locs, 2);
        CGContextDrawLinearGradient(ctx, grad, CGPointMake(x, y), CGPointMake(x + width, y), 0);
        CGGradientRelease(grad);
        CGColorSpaceRelease(cs);

        // Top glossy highlight
        CGContextSetRGBFillColor(ctx, 1.0, 1.0, 1.0, 0.22);
        CGContextFillRect(ctx, CGRectMake(x + pad, y + height * 0.5, inner_w, height * 0.5 - pad));
        CGContextRestoreGState(ctx);
    }
}

} // namespace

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
        CGBitmapInfo bitmap_info = kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst;
        CGContextRef ctx = CGBitmapContextCreate(out_bgra_pixels, width, height, 8, pitch_bytes, cs, bitmap_info);
        if (!ctx) {
            CGColorSpaceRelease(cs);
            return;
        }

        // Background gradient (classic Sims 2 royal blue)
        const CGFloat locs[3] = {0.0, 0.55, 1.0};
        const CGFloat cols[12] = {
            0.03, 0.08, 0.20, 1.0,
            0.08, 0.22, 0.48, 1.0,
            0.04, 0.11, 0.27, 1.0,
        };
        CGGradientRef bg_grad = CGGradientCreateWithColorComponents(cs, cols, locs, 3);
        CGContextDrawLinearGradient(ctx, bg_grad, CGPointMake(0, 0), CGPointMake(0, height), 0);
        CGGradientRelease(bg_grad);

        const CGFloat cx = width * 0.5;
        DrawFacetedPlumbob(ctx, cx, height * 0.65, 110.0, 190.0);

        DrawCenteredText(ctx, state.title, cx, height * 0.41, 44.0, true, 1.0, 1.0, 1.0, 1.0);
        DrawCenteredText(ctx, state.subtitle, cx, height * 0.355, 18.0, false, 0.62, 0.82, 1.0, 0.90);

        DrawSims2ProgressBar(ctx, cx, height * 0.23, 540.0, 26.0, state.progress);

        DrawCenteredText(ctx, state.status, cx, height * 0.16, 18.0, true, 0.92, 0.97, 1.0, 0.95);
        DrawCenteredText(ctx, state.detail, cx, height * 0.09, 14.0, false, 0.65, 0.78, 0.95, 0.80);

        CGContextRelease(ctx);
        CGColorSpaceRelease(cs);
    }
}

} // namespace sims2
