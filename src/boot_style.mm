// The Sims 2 specifics of the boot screen: plumbob logo, title and colors.
// The layout, text and progress drawing live in macky-core (macky/boot_screen.hpp).
#import <CoreGraphics/CoreGraphics.h>

#include "sims2/boot_screen_sims2.hpp"
#include "sims2/boot_style.hpp"

namespace sims2 {

namespace {

// The plumbob: a green octahedron seen from the side, six shaded facets and a pale outline.
// `cg_context` has the Core Graphics origin at the bottom-left; (cx, cy) is the center of the box.
void DrawPlumbob(const macky::boot_screen::LogoArea& area) {
    CGContextRef ctx = static_cast<CGContextRef>(area.cg_context);
    const CGFloat cx = area.cx, cy = area.cy, w = area.width, h = area.height, s = area.scale;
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

} // namespace

macky::boot_screen::Style MakeBootStyle(std::shared_ptr<const BootArt> art) {
    macky::boot_screen::Style style;
    style.title = "The Sims 2";
    style.subtitle = "MackyGames · Apple Silicon Metal";
    style.draw_logo = DrawPlumbob; // only used by the generic drawing; the hook below replaces it
    style.render = art ? MakeOriginalBootRenderer(std::move(art)) : macky::boot_screen::ScreenRenderer(RenderSims2BootScreen);

    // Navy gradient with a periwinkle tile veil, a cream active tile and a pale green -> cyan bar.
    auto& p = style.palette;
    p.bg_bottom = {0.03f, 0.08f, 0.20f, 1.0f};
    p.bg_middle = {0.08f, 0.22f, 0.48f, 1.0f};
    p.bg_top = {0.04f, 0.11f, 0.27f, 1.0f};
    p.glow = {0.30f, 0.42f, 0.85f, 0.22f};
    p.tile_veil = {115.0f / 255, 118.0f / 255, 198.0f / 255, 0.32f};
    p.tile_active = {245.0f / 255, 248.0f / 255, 220.0f / 255, 0.35f};
    p.tile_stroke = {210.0f / 255, 215.0f / 255, 1.0f, 0.22f};
    p.bar_track = {1.0f, 1.0f, 1.0f, 0.10f};
    p.bar_fill_start = {0.80f, 0.95f, 0.68f, 0.95f};
    p.bar_fill_end = {0.62f, 0.93f, 0.92f, 0.95f};
    p.bar_stroke = {210.0f / 255, 215.0f / 255, 1.0f, 0.30f};
    p.title = {1.0f, 1.0f, 1.0f, 1.0f};
    p.subtitle = {0.62f, 0.82f, 1.0f, 0.90f};
    p.status = {1.0f, 1.0f, 1.0f, 0.96f};
    p.detail = {0.72f, 0.78f, 0.95f, 0.85f};
    return style;
}

} // namespace sims2
