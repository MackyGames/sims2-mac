// The Sims 2 loading screen, native, without starting the game (macky/boot_screen_preview.hpp).
//   sims2_loading_preview <game folder>             window with controls
//   sims2_loading_preview <game folder> --png <dir> captures at several points
// The art is read from the player's copy; the captures contain it, so they stay out of git.
#include "macky/boot_screen_preview.hpp"
#include "sims2/boot_art.hpp"
#include "sims2/boot_style.hpp"
#include "sims2/loading_jokes.hpp"

#include <chrono>
#include <cstdio>
#include <filesystem>

using namespace macky::boot_screen;

// Samples; the game takes them from locale/ (sims2.joke.*).
static const char* const kJokes[] = {"Teleporting Sims from Windows…", "Converting brains…", "Replanting gardens…", "Assembling furniture without instructions…"};

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: sims2_loading_preview <game folder> [--png <dir>]\n");
        return 2;
    }
    auto art = sims2::LoadBootArt(argv[1]);
    if (!art) std::fprintf(stderr, "no loading screen art in %s: showing the fallback\n", argv[1]);
    Style style = sims2::MakeBootStyle(art);
    std::vector<uint32_t> px;
    auto render = [&](State s, uint32_t w, uint32_t h, float scale) {
        // As in main.cpp: the count joins the status line and the second line is a joke.
        s.count = s.detail;
        s.detail = kJokes[static_cast<size_t>(s.time_s / sims2::kJokeSeconds) % std::size(kJokes)];
        px.resize(static_cast<size_t>(w) * h);
        Render(style, s, w, h, px.data(), w * 4, scale);
    };
    Preview p;
    p.title = "The Sims 2 — loading screen";
    // Sample stages and times; main.cpp has the real ones.
    p.stages = {{{"shaders", 1}, "Preparing the graphics…", "{0} of {1} visual effects", 2140},
                {{"native", 43}, "Preparing the game for this Mac…", "{0} of {1} parts", 174},
                {{"engine", 8}, "Starting the game…", "", 0}};
    p.draw = [&](void* layer, const State& s, uint32_t w, uint32_t h, float scale) {
        if (!w || !h) return;
        render(s, w, h, scale);
        PresentPixels(layer, px, w, h);
    };
    if (argc < 4 || std::string(argv[2]) != "--png") return RunPreview(std::move(p));

    const std::string dir = argv[3];
    std::filesystem::create_directories(dir);
    auto shot = [&](const std::string& name, const State& s, uint32_t w, uint32_t h, float scale) {
        render(s, w, h, scale);
        if (!WritePng(dir + "/" + name + ".png", px, w, h)) std::fprintf(stderr, "failed: %s\n", name.c_str());
    };
    for (int pct : {0, 20, 50, 80, 100}) shot("load_" + std::to_string(pct), PreviewState(p, static_cast<float>(pct) / 100, false, 100 + pct * 5, false), 2560, 1600, 2);
    // The end of the conversion: grey, the splash of color, color. The stage before the last ends at 0.85 of the bar.
    for (const bool calm : {false, true}) {
        const double t0 = calm ? 900 : 800;
        render(PreviewState(p, .84f, false, t0, calm), 2560, 1600, 2);
        for (int i = 0; i <= 14; ++i) {
            const State s = PreviewState(p, .86f, false, t0 + .1 + i * .1, calm);
            shot(std::string(calm ? "calm_" : "splash_") + std::to_string(i * 100) + "ms", s, 2560, 1600, 2);
        }
    }
    shot("no_count", PreviewState(p, .5f, true, 1000, false), 2560, 1600, 2);
    shot("reduce_motion", PreviewState(p, .7f, false, 2000, true), 2560, 1600, 2);
    render(PreviewState(p, .40f, false, 3000, false), 2560, 1600, 2);
    shot("pop", PreviewState(p, .43f, false, 3000.4, false), 2560, 1600, 2);
    shot("pop", PreviewState(p, .43f, false, 3000.5, false), 2560, 1600, 2);
    shot("small_640", PreviewState(p, .6f, false, 4000, false), 640, 400, 1);
    shot("wide_21_9", PreviewState(p, .6f, false, 5000, false), 2580, 1080, 1);
    shot("tall", PreviewState(p, .6f, false, 6000, false), 900, 1400, 1);
    auto cost = [&](const char* what, float progress, double t0) {
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < 60; ++i) render(PreviewState(p, progress, false, t0 + i / 60.0, false), 2560, 1600, 2);
        std::printf("one frame at 2560x1600, %s: %.1f ms\n", what, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / 60);
    };
    render(PreviewState(p, .6f, false, 7000, false), 2560, 1600, 2);
    cost("grey", .6f, 7000);
    cost("splash", .9f, 7001);
    cost("color", .9f, 7003);
    return 0;
}
