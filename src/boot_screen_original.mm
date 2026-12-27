// The loading screen of The Sims 2 as the game draws it, with our single bar split into stages.
//
// The plate in the player's copy is the finished picture. Before a tile is lit it is periwinkle like the rest of the
// map; lighting it brings its real colors back after a short white pop, in the scattered order of the original, and a
// pale tile hops around while something is running. Everything is laid out in plate pixels.
#import <CoreGraphics/CoreGraphics.h>
#import <CoreText/CoreText.h>
#import <Foundation/Foundation.h>

#include "sims2/boot_art.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace sims2 {
namespace {

using macky::boot_screen::RenderTarget;
using macky::boot_screen::State;
using macky::progress::StageState;

constexpr int kCols = 7, kRows = 5, kTiles = kCols * kRows;
// Measured on the 1300x980 plate.
constexpr double kPlateW = 1300, kPlateH = 980, kFrame = 13; // frame: the plate's dark rounded border, left out
constexpr double kTileX = 256.5, kTileY = 224.5, kTileW = 105.5, kTileH = 106.5, kPitchX = 113.5, kPitchY = 113.3, kTileR = 9;
constexpr double kBarX = 256.5, kBarY = 198, kBarW = 787, kBarH = 19.5, kBarR = 7;
constexpr double kGridCx = 650, kGridCy = 491;

constexpr double kTextCy = kTileY + 4 * kPitchY + kTileH / 2, kTextW = 600; // the text sits in the last row of tiles
constexpr double kSplashTime = 1.3, kCalmTime = 0.9;
constexpr double kPopGap = 0.36;   // seconds between two white pops: under three per second
constexpr double kPopTime = 0.55, kHopTime = 0.6;

double Clamp01(double v) { return std::clamp(v, 0.0, 1.0); }
double Smooth(double v) { v = Clamp01(v); return v * v * (3 - 2 * v); }
CGRect TileRect(int i) { return CGRectMake(kTileX + (i % kCols) * kPitchX, kTileY + (i / kCols) * kPitchY, kTileW, kTileH); }

// A fixed scattered order: the same on every launch, so progress always looks the same.
std::array<int, kTiles> ScatteredOrder() {
    std::array<int, kTiles> o{};
    for (int i = 0; i < kTiles; ++i) o[static_cast<size_t>(i)] = i;
    uint32_t seed = 2004;
    for (int i = kTiles - 1; i > 0; --i) {
        seed = seed * 1664525u + 1013904223u;
        std::swap(o[static_cast<size_t>(i)], o[(seed >> 16) % static_cast<uint32_t>(i + 1)]);
    }
    return o;
}

void RoundRect(CGContextRef c, CGRect r, CGFloat radius) {
    radius = std::min({radius, r.size.width / 2, r.size.height / 2});
    if (radius <= 0) return;
    CGPathRef p = CGPathCreateWithRoundedRect(r, radius, radius, nullptr);
    CGContextAddPath(c, p);
    CGPathRelease(p);
}

CGImageRef MakeImage(const BootImage& img, CGColorSpaceRef cs) { // no copy: `img` must outlive it
    CGDataProviderRef d = CGDataProviderCreateWithData(nullptr, img.pixels.data(), img.pixels.size() * 4, nullptr);
    CGImageRef out = CGImageCreate(img.width, img.height, 8, 32, img.width * 4u, cs, kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst, d, nullptr, true, kCGRenderingIntentDefault);
    CGDataProviderRelease(d);
    return out;
}

// CGContextDrawImage in a context whose y axis points down.
void DrawImage(CGContextRef c, CGImageRef img, CGRect r) {
    CGContextSaveGState(c);
    CGContextTranslateCTM(c, r.origin.x, r.origin.y + r.size.height);
    CGContextScaleCTM(c, 1, -1);
    CGContextDrawImage(c, CGRectMake(0, 0, r.size.width, r.size.height), img);
    CGContextRestoreGState(c);
}

CTLineRef MakeLine(const std::string& text, CGFloat size, bool bold) {
    NSString* s = text.empty() ? nil : [NSString stringWithUTF8String:text.c_str()];
    if (!s) return nullptr;
    CTFontRef font = CTFontCreateWithName(bold ? CFSTR("HelveticaNeue-Bold") : CFSTR("HelveticaNeue-Medium"), size, nullptr);
    CGColorRef ink = CGColorCreateGenericRGB(1, 1, 1, 1);
    NSAttributedString* a = [[NSAttributedString alloc] initWithString:s attributes:@{(__bridge id)kCTFontAttributeName : (__bridge id)font, (__bridge id)kCTForegroundColorAttributeName : (__bridge id)ink}];
    CTLineRef line = CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)a);
    CGColorRelease(ink);
    CFRelease(font);
    return line;
}

// Centered at x, shortened with an ellipsis when wider than `max_w`. Font size and widths in plate pixels.
void DrawText(CGContextRef c, const std::string& text, CGFloat cx, CGFloat baseline, CGFloat max_w, CGFloat size, bool bold, CTLineTruncationType cut) {
    CTLineRef line = MakeLine(text, size, bold);
    if (!line) return;
    // A long translation gets a little smaller before it loses words.
    if (const double w = CTLineGetTypographicBounds(line, nullptr, nullptr, nullptr); w > max_w) {
        size *= std::max(0.82, max_w / w * 0.995);
        CFRelease(line);
        line = MakeLine(text, size, bold);
    }
    if (CTLineGetTypographicBounds(line, nullptr, nullptr, nullptr) > max_w) {
        CTLineRef dots = MakeLine("…", size, bold);
        CTLineRef fitted = CTLineCreateTruncatedLine(line, max_w, cut, dots);
        CFRelease(dots);
        CFRelease(line);
        line = fitted;
        if (!line) return;
    }
    CGContextSetTextMatrix(c, CGAffineTransformMakeScale(1, -1));
    CGContextSetTextPosition(c, cx - CTLineGetTypographicBounds(line, nullptr, nullptr, nullptr) / 2, baseline);
    CTLineDraw(line, c);
    CFRelease(line);
}

class OriginalScreen {
public:
    explicit OriginalScreen(std::shared_ptr<const BootArt> art) : art_(std::move(art)) {
        lit_at_.fill(kNever);
        cs_ = CGColorSpaceCreateDeviceRGB();
    }
    ~OriginalScreen() { CGColorSpaceRelease(cs_); }
    OriginalScreen(const OriginalScreen&) = delete;
    OriginalScreen& operator=(const OriginalScreen&) = delete;

    void Draw(const RenderTarget& t, const State& s) {
        @autoreleasepool {
            if (t.width != w_ || t.height != h_) BuildLayers(t.width, t.height);
            UpdateTiles(s);
            for (uint32_t y = 0; y < h_; ++y) std::memcpy(static_cast<uint8_t*>(t.pixels) + static_cast<size_t>(y) * t.pitch_bytes, dim_.data() + static_cast<size_t>(y) * w_, w_ * 4u);
            CGContextRef c = Context(t.pixels, t.pitch_bytes);
            if (!c) return;
            DrawTiles(c, s);
            DrawBar(c, s);
            if (logo_) DrawImage(c, logo_.get(), logo_rect_);
            DrawGrey(c, t, s);
            // Points on the smallest windows, plate pixels on the rest.
            const CGFloat px = std::max<CGFloat>(t.scale, 0.5) / k_;
            const CGFloat big = std::max<CGFloat>(16, 13 * px), small = std::max<CGFloat>(14, 11 * px);
            // The block is centered in the row: capital height above the first baseline, `step` to the next ones.
            const CGFloat step = small * 1.6, lines = s.hint.empty() ? 1 : 2;
            const CGFloat first = kTextCy + (big * 0.72 - step * lines) / 2;
            DrawText(c, macky::boot_screen::StatusLine(s), kGridCx, first, kTextW, big, true, kCTLineTruncationEnd);
            DrawText(c, s.detail, kGridCx, first + step, kTextW, small, false, kCTLineTruncationEnd);
            DrawText(c, s.hint, kGridCx, first + step * 2, kTextW, small, false, kCTLineTruncationEnd);
            CGContextRelease(c);
        }
    }

private:
    static constexpr double kNever = -1e18;
    struct ImageRelease { void operator()(CGImageRef i) const { CGImageRelease(i); } };
    using Image = std::unique_ptr<CGImage, ImageRelease>;

    // Drawing in plate pixels, y down, on a buffer of the window's size.
    CGContextRef Context(void* pixels, size_t pitch) const {
        CGContextRef c = CGBitmapContextCreate(pixels, w_, h_, 8, pitch, cs_, kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst);
        if (!c) return nullptr;
        CGContextTranslateCTM(c, 0, h_);
        CGContextScaleCTM(c, 1, -1);
        CGContextTranslateCTM(c, w_ / 2.0 - kGridCx * k_, h_ / 2.0 - kGridCy * k_);
        CGContextScaleCTM(c, k_, k_);
        return c;
    }

    void BuildLayers(uint32_t w, uint32_t h) {
        w_ = w, h_ = h;
        // Fill the window with the map, but never let the grid leave it (very wide or very tall windows): the rest is
        // the same map mirrored, so there is no seam and no black band.
        k_ = std::max(w / (kPlateW - 2 * kFrame), h / (kPlateH - 2 * kFrame));
        k_ = std::min({k_, h * 0.84 / 590.0, w * 0.92 / 788.0});
        lit_.assign(static_cast<size_t>(w) * h, 0xFF000000u);
        Image plate(MakeImage(art_->plate, cs_));
        Image inner(CGImageCreateWithImageInRect(plate.get(), CGRectMake(kFrame, kFrame, kPlateW - 2 * kFrame, kPlateH - 2 * kFrame)));
        CGContextRef c = Context(lit_.data(), w * 4u);
        CGContextSetInterpolationQuality(c, kCGInterpolationHigh);
        const CGRect r = CGRectMake(kFrame, kFrame, kPlateW - 2 * kFrame, kPlateH - 2 * kFrame);
        for (int my = -1; my <= 1; ++my) {
            for (int mx = -1; mx <= 1; ++mx) {
                CGContextSaveGState(c);
                CGContextTranslateCTM(c, kPlateW / 2 + mx * r.size.width, kPlateH / 2 + my * r.size.height);
                CGContextScaleCTM(c, mx ? -1 : 1, my ? -1 : 1);
                DrawImage(c, inner.get(), CGRectMake(-r.size.width / 2, -r.size.height / 2, r.size.width, r.size.height));
                CGContextRestoreGState(c);
            }
        }
        CGContextRelease(c);

        // Not lit yet: the map's own yellow goes back to periwinkle by its brightness; the panel is already that color.
        dim_ = lit_;
        for (uint32_t& p : dim_) {
            const double b = (p & 255) / 255.0, g = ((p >> 8) & 255) / 255.0, q = ((p >> 16) & 255) / 255.0;
            const double warm = Clamp01((std::max(q, g) - b + 0.10) / 0.16);
            if (warm <= 0) continue;
            const double l = Clamp01((0.3 * q + 0.59 * g + 0.11 * b - 0.10) / 0.62);
            auto mix = [&](double from, double lo, double hi) { return static_cast<uint32_t>(std::lround(255 * (from + (lo + (hi - lo) * l - from) * warm))); };
            p = 0xFF000000u | mix(q, .22, .66) << 16 | mix(g, .24, .68) << 8 | mix(b, .44, .86);
        }
        // White text needs a darker panel (4.5:1): the navy the panel already has behind the logo, with soft edges.
        for (uint32_t y = 0; y < h; ++y) {
            const double py = (y - h / 2.0) / k_ + kGridCy, dy = std::abs(py - kTextCy), a = .66 * Smooth((86 - dy) / 46);
            if (a <= 0) continue;
            for (uint32_t x = 0; x < w; ++x) {
                const double v = a * Smooth((352 - std::abs((x - w / 2.0) / k_)) / 60);
                if (v <= 0) continue;
                for (auto* layer : {&lit_, &dim_}) {
                    uint32_t& p = (*layer)[static_cast<size_t>(y) * w + x];
                    auto mix = [&](int shift, double to) { return static_cast<uint32_t>(((p >> shift) & 255) * (1 - v) + to * v) << shift; };
                    p = 0xFF000000u | mix(16, 38) | mix(8, 44) | mix(0, 112);
                }
            }
        }
        c = Context(dim_.data(), w * 4u);
        for (int i = 0; i < kTiles; ++i) {
            RoundRect(c, TileRect(i), kTileR);
            CGContextSetRGBFillColor(c, .47, .49, .80, TextRow(i) ? .10 : .30);
            CGContextFillPath(c);
        }
        CGContextRelease(c);
        lit_image_.reset();
        CGDataProviderRef d = CGDataProviderCreateWithData(nullptr, lit_.data(), lit_.size() * 4, nullptr);
        lit_image_.reset(CGImageCreate(w, h, 8, 32, w * 4u, cs_, kCGBitmapByteOrder32Little | kCGImageAlphaNoneSkipFirst, d, nullptr, false, kCGRenderingIntentDefault));
        CGDataProviderRelease(d);

        // The logo once at its final size, so a frame only copies it.
        logo_.reset();
        if (!art_->logo.pixels.empty()) {
            const double f = std::min(400.0 / art_->logo.width, 262.0 / art_->logo.height);
            const double lw = std::ceil(art_->logo.width * f * k_), lh = std::ceil(art_->logo.height * f * k_);
            logo_rect_ = CGRectMake(kGridCx - lw / k_ / 2, 458 - lh / k_ / 2, lw / k_, lh / k_);
            Image full(MakeImage(art_->logo, cs_));
            CGContextRef lc = CGBitmapContextCreate(nullptr, static_cast<size_t>(lw), static_cast<size_t>(lh), 8, 0, cs_, kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst);
            CGContextSetInterpolationQuality(lc, kCGInterpolationHigh);
            CGContextDrawImage(lc, CGRectMake(0, 0, lw, lh), full.get());
            logo_.reset(CGBitmapContextCreateImage(lc));
            CGContextRelease(lc);
        }
    }

    // Tiles follow the whole bar. A tile that is due waits its turn when another one has just popped; a big jump
    // (a stage that had nothing to do) lights the backlog together, without white.
    void UpdateTiles(const State& s) {
        const int due = s.progress >= 1 ? kTiles : static_cast<int>(Clamp01(s.progress) * kTiles);
        const bool settle = !seen_ || s.time_s < last_time_ || s.time_s - last_time_ > 2;
        seen_ = true;
        last_time_ = s.time_s;
        if (due < lit_count_) { // only the preview goes back
            lit_count_ = due;
            for (int i = due; i < kTiles; ++i) lit_at_[Tile(i)] = kNever;
        }
        while (lit_count_ < due) {
            const bool backlog = settle || s.reduce_motion || due - lit_count_ > 4;
            if (!backlog && s.time_s - last_pop_ < kPopGap) break;
            const size_t t = Tile(lit_count_++);
            lit_at_[t] = settle ? s.time_s - 10 : s.time_s;
            pop_[t] = !backlog;
            if (!backlog) last_pop_ = s.time_s;
        }
    }
    static bool TextRow(int tile) { return tile / kCols == 4 && tile % kCols > 0 && tile % kCols < kCols - 1; }
    size_t Tile(int nth) const { return static_cast<size_t>(order_[static_cast<size_t>(nth)]); }

    void DrawTiles(CGContextRef c, const State& s) {
        const CGRect window = CGRectMake(kGridCx - w_ / 2.0 / k_, kGridCy - h_ / 2.0 / k_, w_ / k_, h_ / k_);
        for (int i = 0; i < kTiles; ++i) {
            const double age = s.time_s - lit_at_[static_cast<size_t>(i)];
            if (lit_at_[static_cast<size_t>(i)] == kNever) continue;
            const CGRect r = TileRect(i);
            CGContextSaveGState(c);
            RoundRect(c, r, kTileR);
            CGContextClip(c);
            CGContextSetAlpha(c, Smooth(age / 0.3));
            CGContextSetInterpolationQuality(c, kCGInterpolationNone);
            DrawImage(c, lit_image_.get(), window);
            const double pop = pop_[static_cast<size_t>(i)] ? (TextRow(i) ? 0.12 : 0.85) * Smooth(age / 0.08) * (1 - Smooth((age - 0.08) / kPopTime)) : 0;
            if (pop > 0) {
                CGContextSetAlpha(c, 1);
                CGContextSetRGBFillColor(c, 1, 1, 0.96, pop);
                CGContextFillRect(c, r);
            }
            CGContextRestoreGState(c);
        }
        if (s.progress >= 1) return;
        // The pale tile that shows something is running: it hops in the original; with Reduce Motion it stays on the
        // next tile to be lit.
        auto pale = [&](int tile, double a) {
            RoundRect(c, TileRect(tile), kTileR);
            CGContextSetRGBFillColor(c, .93, .94, 1, (TextRow(tile) ? .12 : .42) * a);
            CGContextFillPath(c);
        };
        if (s.reduce_motion) {
            if (lit_count_ < kTiles) pale(static_cast<int>(Tile(lit_count_)), 1);
            return;
        }
        const double beat = std::max(0.0, s.time_s) / kHopTime;
        const auto n = static_cast<uint32_t>(beat);
        const double k = Smooth((beat - n) / 0.45);
        pale(Hop(n), k);
        if (n > 0) pale(Hop(n - 1), 1 - k);
    }
    // Anywhere on the grid except the rows with text, and never the same tile twice in a row.
    static int Hop(uint32_t n) {
        auto at = [](uint32_t v) { v ^= v >> 15; v *= 2246822519u; v ^= v >> 13; v *= 3266489917u; return static_cast<int>((v ^ (v >> 16)) % (kCols * 3)); };
        const int now = at(n + 1), before = at(n);
        return now == before ? (now + 5) % (kCols * 3) : now;
    }

    // Everything is grey while the game is being converted (every stage before the last). When that ends, paint bursts
    // from the logo and the color comes back, once. With Reduce Motion the color fades in.
    void DrawGrey(CGContextRef c, const RenderTarget& t, const State& s) {
        bool converting = false;
        for (size_t i = 0; i + 1 < s.stages.size(); ++i) converting |= s.stages[i].state == StageState::Pending || s.stages[i].state == StageState::Active;
        if (converting) splash_at_ = kNever;
        else if (grey_) splash_at_ = s.time_s;
        grey_ = converting;
        const double age = s.time_s - splash_at_, length = s.reduce_motion ? kCalmTime : kSplashTime;
        if (!converting && (splash_at_ == kNever || age < 0 || age >= length)) return;
        if (!converting && !s.reduce_motion) { // the frame in color, to show inside the paint
            CGContextFlush(c);
            color_.resize(static_cast<size_t>(w_) * h_);
            for (uint32_t y = 0; y < h_; ++y) std::memcpy(color_.data() + static_cast<size_t>(y) * w_, static_cast<uint8_t*>(t.pixels) + static_cast<size_t>(y) * t.pitch_bytes, w_ * 4u);
        }
        const auto keep = static_cast<uint32_t>(converting || !s.reduce_motion ? 0 : 256 * Smooth(age / length));
        auto* pixels = static_cast<uint8_t*>(t.pixels);
        const size_t pitch = t.pitch_bytes, bands = 16;
        const uint32_t w = w_, h = h_;
        dispatch_apply(bands, DISPATCH_APPLY_AUTO, ^(size_t band) {
            for (size_t y = h * band / bands; y < h * (band + 1) / bands; ++y) {
                auto* p = reinterpret_cast<uint32_t*>(pixels + y * pitch);
                for (uint32_t x = 0; x < w; ++x) {
                    const uint32_t b = p[x] & 255, g = (p[x] >> 8) & 255, r = (p[x] >> 16) & 255, l = (54 * r + 183 * g + 19 * b) >> 8;
                    auto mix = [&](uint32_t v) { return (l * (256 - keep) + v * keep) >> 8; };
                    p[x] = 0xFF000000u | mix(r) << 16 | mix(g) << 8 | mix(b);
                }
            }
        });
        if (converting || s.reduce_motion) return;
        const double u = age / length, reach = std::hypot(w_, h_) / 2 / k_ * 1.35 * (1 - std::pow(1 - u, 2.4));
        const double cx = kGridCx, cy = 458;
        auto front = [&](double size, double turn) { // the front runs in fingers, like thrown paint
            CGMutablePathRef p = CGPathCreateMutable();
            for (int i = 0; i < 240; ++i) {
                const double a = i * 2 * M_PI / 240;
                const double r = size * (.86 + .11 * std::sin(a * 5 + .7 + turn) + .08 * std::sin(a * 9 + 2.1 - turn) + .05 * std::sin(a * 17 + 4));
                const double x = cx + r * std::cos(a), y = cy + r * std::sin(a);
                i ? CGPathAddLineToPoint(p, nullptr, x, y) : CGPathMoveToPoint(p, nullptr, x, y);
            }
            CGPathCloseSubpath(p);
            CGContextAddPath(c, p);
            CGPathRelease(p);
        };
        // The colors of the game: the plumbob, the bar and the sky blue of the logo. They run ahead of the picture.
        static constexpr double kPaint[3][3] = {{.42, .80, .12}, {1, .86, .24}, {.20, .58, .96}};
        for (int i = 0; i < 48; ++i) { // drops ahead of the front, which then covers them
            const double h1 = Hash(i * 3 + 1), h2 = Hash(i * 3 + 2), h3 = Hash(i * 3 + 3);
            const double a = (i + h1) * 2 * M_PI / 48, d = reach * (1.12 + .46 * h2), r = (6 + 26 * h3 * h3) * std::min(1.0, u * 6);
            const auto& k = kPaint[i % 3];
            CGContextSetRGBFillColor(c, k[0], k[1], k[2], 1);
            CGContextFillEllipseInRect(c, CGRectMake(cx + d * std::cos(a) - r, cy + d * std::sin(a) - r, 2 * r, 2 * r));
        }
        for (int i = 0; i < 3; ++i) {
            const auto& k = kPaint[i];
            front(reach * (1.24 - .08 * i), 1.3 * (i + 1));
            CGContextSetRGBFillColor(c, k[0], k[1], k[2], 1);
            CGContextFillPath(c);
        }
        CGContextSaveGState(c);
        front(reach, 0);
        CGContextClip(c);
        PaintColor(c);
        CGContextRestoreGState(c);
    }
    static double Hash(int n) { return std::fmod(std::abs(std::sin(n * 12.9898) * 43758.5453), 1.0); }
    void PaintColor(CGContextRef c) const {
        CGDataProviderRef d = CGDataProviderCreateWithData(nullptr, color_.data(), color_.size() * 4, nullptr);
        Image img(CGImageCreate(w_, h_, 8, 32, w_ * 4u, cs_, kCGBitmapByteOrder32Little | kCGImageAlphaNoneSkipFirst, d, nullptr, false, kCGRenderingIntentDefault));
        CGDataProviderRelease(d);
        CGContextSetInterpolationQuality(c, kCGInterpolationNone);
        DrawImage(c, img.get(), CGRectMake(kGridCx - w_ / 2.0 / k_, kGridCy - h_ / 2.0 / k_, w_ / k_, h_ / k_));
    }

    void DrawBar(CGContextRef c, const State& s) {
        struct Piece { double x0, x1, fill; bool active, counted, failed; };
        std::vector<Piece> pieces;
        for (const auto& v : s.stages) pieces.push_back({v.start, v.end, v.fill, v.state == StageState::Active, v.counted, v.state == StageState::Failed});
        if (pieces.empty()) pieces.push_back({0, 1, Clamp01(s.progress), false, true, false});
        for (size_t i = 0; i < pieces.size(); ++i) {
            const Piece& p = pieces[i];
            const double gap = 2.5, x0 = kBarX + kBarW * p.x0 + (i ? gap : 0), x1 = kBarX + kBarW * p.x1 - (i + 1 < pieces.size() ? gap : 0);
            const CGRect r = CGRectMake(x0, kBarY, std::max(3.0, x1 - x0), kBarH);
            CGContextSaveGState(c);
            RoundRect(c, r, kBarR);
            CGContextClip(c);
            CGContextSetRGBFillColor(c, .17, .20, .46, .62);
            CGContextFillRect(c, r);
            const double fw = r.size.width * Clamp01(p.fill);
            if (fw > 0) Cream(c, CGRectMake(r.origin.x, r.origin.y, fw, kBarH), p.failed ? 0.45 : 1);
            if (p.active && !p.counted) Activity(c, CGRectMake(r.origin.x + fw, r.origin.y, r.size.width - fw, kBarH), s);
            CGContextRestoreGState(c);
            RoundRect(c, CGRectInset(r, .5, .5), kBarR);
            CGContextSetRGBStrokeColor(c, .86, .89, 1, p.active ? .95 : .5);
            CGContextSetLineWidth(c, 1);
            CGContextStrokePath(c);
        }
    }
    // The original's bar: cream turning to soft yellow, with the glass highlight of its tiles.
    void Cream(CGContextRef c, CGRect r, double a) const {
        const CGFloat at[3] = {0, .5, 1};
        const CGFloat col[12] = {1, 1, .90, a, .98, .95, .66, a, .90, .84, .42, a};
        CGGradientRef g = CGGradientCreateWithColorComponents(cs_, col, at, 3);
        CGContextSaveGState(c);
        CGContextClipToRect(c, r);
        CGContextDrawLinearGradient(c, g, r.origin, CGPointMake(r.origin.x, CGRectGetMaxY(r)), 0);
        CGContextRestoreGState(c);
        CGGradientRelease(g);
    }
    // A stage without a count: a light that travels along its segment. It says "working", never "this much".
    // With Reduce Motion the segment fades slowly instead.
    void Activity(CGContextRef c, CGRect r, const State& s) const {
        CGContextSetRGBFillColor(c, .98, .95, .66, s.reduce_motion ? macky::boot_screen::CalmFade(s.time_s) : .22);
        CGContextFillRect(c, r);
        if (s.reduce_motion) return;
        const double span = std::clamp<double>(r.size.width * .35, 24, 110), period = 1.8;
        const double x = r.origin.x - span + (r.size.width + span) * (std::fmod(std::max(0.0, s.time_s), period) / period);
        const CGFloat at[3] = {0, .5, 1};
        const CGFloat col[12] = {1, .97, .74, 0, 1, .97, .74, .85, 1, .97, .74, 0};
        CGGradientRef g = CGGradientCreateWithColorComponents(cs_, col, at, 3);
        CGContextDrawLinearGradient(c, g, CGPointMake(x, 0), CGPointMake(x + span, 0), 0);
        CGGradientRelease(g);
    }

    std::shared_ptr<const BootArt> art_;
    CGColorSpaceRef cs_ = nullptr;
    uint32_t w_ = 0, h_ = 0;
    double k_ = 1; // window pixels per plate pixel
    std::vector<uint32_t> lit_, dim_, color_;
    bool grey_ = false;
    double splash_at_ = kNever;
    Image lit_image_, logo_;
    CGRect logo_rect_{};
    const std::array<int, kTiles> order_ = ScatteredOrder();
    std::array<double, kTiles> lit_at_{};
    std::array<bool, kTiles> pop_{};
    int lit_count_ = 0;
    double last_time_ = 0, last_pop_ = kNever;
    bool seen_ = false;
};

} // namespace

macky::boot_screen::ScreenRenderer MakeOriginalBootRenderer(std::shared_ptr<const BootArt> art) {
    auto screen = std::make_shared<OriginalScreen>(std::move(art));
    return [screen](const RenderTarget& t, const State& s) { screen->Draw(t, s); };
}

} // namespace sims2
