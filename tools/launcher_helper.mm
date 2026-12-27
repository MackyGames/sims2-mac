// The Sims 2 launcher's helper: finds, checks, copies and prepares the player's copy, and reads its pictures.
// It answers with macky::steps lines (step_lines.hpp) on stdout and stops cleanly on SIGTERM, keeping what is done.
//   scan                                    every copy on this Mac         {"result":"copy", ...} each, then done
//   check <folder>                          one folder the player chose    {"result":"copy", ...}
//   copy <root> <dest> <steam|ea|disc|pc>   copies or resumes
//   remove <dest>                           deletes a copy of ours; never the original nor the saved games
//   prepare <root>                          native module, before the first start
//   art <root> [language]                   {"result":"picture","name":...,"png":<base64>} each; nothing is kept on disk
//   settings                                {"result":"settings", ...}
//   set <fullscreen|surround|share> <0|1>
#import <Foundation/Foundation.h>
#import <ImageIO/ImageIO.h>

#include "macky/formats/dbpf.hpp"
#include "macky/game_launch.hpp"
#include "macky/image_snapshot.hpp"
#include "macky/install.hpp"
#include "macky/prepare_screen.hpp"
#include "macky/shared_cache.hpp"
#include "macky/step_lines.hpp"
#include "macky/window_layer.hpp"
#include "sims2/language.hpp"
#include "sims2/launcher_data.hpp"
#include "sims2/steam_guest.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <map>
#include <thread>

namespace fs = std::filesystem;
namespace steps = macky::steps;

namespace {

constexpr const char* kGameId = "sims2-mac";
steps::Writer out;

std::string StateDir() {
    const std::string dir = macky::game::StateDir(macky::game::HomeDir(), "TheSims2");
    std::error_code ec;
    fs::create_directories(dir, ec);
    return dir;
}
std::string UserProps() { return macky::game::HomeDir() + "/Documents/Games/The Sims 2/Config/userProps.xml"; }

// ---- Copies ----

void ReportCopy(const sims2::CopyCheck& c, const std::string& source) {
    steps::Object o;
    o.Text("result", "copy").Text("state", sims2::CopyStateName(c.state));
    if (c.state != sims2::CopyState::NotTheGame) {
        macky::install::Tree tree;
        macky::install::Marker marker;
        const bool ours = macky::install::ReadMarker(c.install.game_root, &marker) && marker.game_id == kGameId;
        macky::install::ListTree(c.install.game_root, &tree);
        o.Text("source", ours ? marker.source : source).Text("root", c.install.game_root).Text("exe", c.install.exe_path);
        o.Flag("known", c.known_exe).Number("bytes", tree.bytes).List("packs", c.packs);
        o.Flag("installed", ours && marker.complete).Flag("unfinished", ours && !marker.complete);
    }
    out.Line(o);
}

int Scan() {
    out.Running("scan");
    ::unsetenv("SIMS2_GAME_DIR");  // a developer's shortcut, not a copy the player has
    for (const auto& i : sims2::DetectInstalls()) {
        if (steps::StopRequested()) return out.Cancelled("scan"), 2;
        if (i.kind == sims2::SourceKind::Disc) {
            out.Line(steps::Object().Text("result", "disc").Text("root", i.game_root));
            continue;
        }
        const sims2::CopyCheck c = sims2::CheckCopy(i.game_root);
        if (c.state != sims2::CopyState::NotForPlayers) ReportCopy(c, i.kind == sims2::SourceKind::Steam ? "steam" : "ea");
    }
    macky::sources::SteamApp app;
    const std::string steam = macky::sources::DefaultSteamRoot();
    std::error_code ec;
    steps::Object o;
    o.Text("result", "steam").Flag("has_library", fs::exists(steam, ec));
    const bool listed = macky::sources::FindSteamApp(macky::sources::SteamLibraries(steam), sims2::kSteamAppId, app);
    o.Flag("listed", listed).Flag("downloaded", listed && app.fully_installed);
    out.Line(o);
    out.Done("scan");
    return 0;
}

int Copy(const std::string& root, const std::string& dest, const std::string& source) {
    const sims2::CopyCheck c = sims2::CheckCopy(root);
    if (c.state != sims2::CopyState::Ok) return out.Failed("copy", sims2::CopyStateName(c.state)), 1;
    std::string current;
    const auto r = macky::install::CopyGame(c.install.game_root, dest, {kGameId, source, c.install.game_root, false},
                                            [&](const macky::install::Progress& p) {
                                                current = p.current;
                                                out.Running("copy", p.done, p.total, p.current);
                                                return !steps::StopRequested();
                                            });
    if (r == macky::install::Result::Ok) return out.Done("copy"), 0;
    if (r == macky::install::Result::Cancelled) return out.Cancelled("copy"), 2;
    out.Failed("copy", macky::install::ResultName(r), current);
    return 1;
}

// ---- Preparing ----

int Prepare(const std::string& root) {
    out.Running("prepare");
    const sims2::CopyCheck c = sims2::CheckCopy(root);
    if (c.state != sims2::CopyState::Ok) return out.Failed("prepare", sims2::CopyStateName(c.state)), 1;
    const std::string state = StateDir();
    // The same values as the game's own preparation (src/main.cpp): both must agree on the module.
    macky::prepare::ScreenParams p;
    p.game_id = "TheSims2";
    p.log_tag = "[TheSims2]";
    p.exe_path = c.install.exe_path;
    p.state_dir = state;
    p.local_coverage_dir = state + "/" + sims2::CoverageDirName(c.exe_sha256);
    p.module_path = state + "/" + sims2::NativeModuleName(c.exe_sha256);
    p.recomp_args = {"--lift-section", ".securom"};
    if (c.install.kind == sims2::SourceKind::Steam) p.image_snapshot = macky::DecryptedSnapshotPath(state, c.exe_sha256);
    macky::prepare::Options o;
    std::string why;
    const auto result = [&](const char* mode) {
        out.Line(steps::Object().Text("result", "prepare").Text("mode", mode));
        out.Done("prepare");
        return 0;
    };
    // Steam's code can be read only after Steam has approved the first start: that start goes without the module.
    if (!macky::prepare::PrepareOptions(p, o, why)) return result("after_first_start");
    macky::prepare::Preparer prep(o);
    const macky::prepare::Plan plan = prep.Evaluate();
    if (plan.tools_missing) return out.Failed("prepare", "tools_missing"), 1;
    if (!plan.must_wait) return result(plan.module_to_load.empty() ? "slower" : "ready");
    if (!prep.Start()) return out.Failed("prepare", "cannot_start"), 1;
    for (;;) {
        const macky::prepare::Progress now = prep.Poll();
        if (steps::StopRequested()) return prep.Cancel(), out.Cancelled("prepare"), 2;  // finished parts stay on disk
        if (now.finished) {
            if (!now.success) return out.Failed("prepare", "build_failed", now.error), 1;
            break;
        }
        if (now.stage == macky::prepare::Stage::Compiling) out.Running("prepare", now.done, now.total);
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
    if (!prep.Finish()) return out.Failed("prepare", "build_failed"), 1;
    return result("ready");
}

// ---- Pictures ----

constexpr uint32_t kImageType = 0x856DDBAC, kUiGroup = 0x499DB772;

CGImageRef Picture(const std::string& pack_folder, const std::string& locale, uint32_t instance) {
    macky::formats::DbpfArchive ui;
    const std::string where = locale.empty() ? "/TSData/Res/UI/ui.package" : "/TSData/Res/Locale/" + locale + "/UI/ui.package";
    if (pack_folder.empty() || !ui.OpenHostFile(pack_folder + where)) return nullptr;
    for (const auto& e : ui.Entries()) {
        std::vector<uint8_t> bytes;
        if (e.type_id != kImageType || e.group_id != kUiGroup || e.instance_id != instance || !ui.ReadEntryDecompressed(e, bytes)) continue;
        NSData* data = [NSData dataWithBytes:bytes.data() length:bytes.size()];
        CGImageSourceRef src = CGImageSourceCreateWithData((__bridge CFDataRef)data, nullptr);
        CGImageRef image = src ? CGImageSourceCreateImageAtIndex(src, 0, nullptr) : nullptr;
        if (src) CFRelease(src);
        return image;
    }
    return nullptr;
}

struct Pixels {
    size_t w = 0, h = 0;
    std::vector<uint8_t> rgba;  // premultiplied
    uint8_t* At(size_t x, size_t y) { return &rgba[(y * w + x) * 4]; }
};
CGContextRef Canvas(Pixels& p) {
    CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef ctx = CGBitmapContextCreate(p.rgba.data(), p.w, p.h, 8, p.w * 4, cs, kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(cs);
    return ctx;
}
Pixels Read(CGImageRef image) {
    Pixels p;
    if (!image) return p;
    p.w = CGImageGetWidth(image), p.h = CGImageGetHeight(image);
    if (p.w == 0 || p.h == 0 || p.w > 8192 || p.h > 8192) return {};
    p.rgba.assign(p.w * p.h * 4, 0);
    if (CGContextRef ctx = Canvas(p)) {
        CGContextDrawImage(ctx, CGRectMake(0, 0, static_cast<CGFloat>(p.w), static_cast<CGFloat>(p.h)), image);
        CGContextRelease(ctx);
    }
    CGImageRelease(image);
    return p;
}
Pixels Cut(Pixels& p, size_t x0, size_t y0, size_t x1, size_t y1) {
    Pixels c;
    if (x1 <= x0 || y1 <= y0 || x1 > p.w || y1 > p.h) return c;
    c.w = x1 - x0, c.h = y1 - y0;
    for (size_t y = y0; y < y1; ++y) c.rgba.insert(c.rgba.end(), p.At(x0, y), p.At(x0, y) + c.w * 4);
    return c;
}
Pixels Trim(Pixels p, uint8_t least = 3) {
    size_t x0 = p.w, y0 = p.h, x1 = 0, y1 = 0;
    for (size_t y = 0; y < p.h; ++y)
        for (size_t x = 0; x < p.w; ++x)
            if (p.At(x, y)[3] >= least) x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x + 1), y1 = std::max(y1, y + 1);
    return Cut(p, x0, y0, x1, y1);
}
bool Send(const std::string& name, Pixels p) {
    if (p.rgba.empty()) return false;
    CGContextRef ctx = Canvas(p);
    CGImageRef image = ctx ? CGBitmapContextCreateImage(ctx) : nullptr;
    NSMutableData* png = [NSMutableData data];
    CGImageDestinationRef dst = CGImageDestinationCreateWithData((__bridge CFMutableDataRef)png, CFSTR("public.png"), 1, nullptr);
    if (image && dst) CGImageDestinationAddImage(dst, image, nullptr);
    const bool ok = image && dst && CGImageDestinationFinalize(dst);
    if (dst) CFRelease(dst);
    if (image) CGImageRelease(image);
    if (ctx) CGContextRelease(ctx);
    if (ok) out.Line(steps::Object().Text("result", "picture").Text("name", name).Text("png", [png base64EncodedStringWithOptions:0].UTF8String));
    return ok;
}

// The upright logo in the player's language. The game has it alone only in English; FreeTime has it in every
// language with its own name below, so that name is cut off at the emptiest row between the two.
Pixels Logo(const sims2::Install& copy, const std::string& language) {
    const sims2::Language* l = sims2::Find(language);
    const std::string locale = l ? l->locale_folder : "";
    const std::string base = sims2::PackFolder(copy, "Base");
    if (locale.empty()) return Trim(Read(Picture(base, "", 0xBC800090)));
    Pixels p = Read(Picture(sims2::PackFolder(copy, "EP7"), locale, 0x8CBB9323));
    if (p.w != 500 || p.h != 500) return Trim(Read(Picture(base, "", 0xBC800090)));
    size_t cut = 330;
    int least = 256;
    for (size_t y = 330; y < 400; ++y) {
        int most = 0;
        for (size_t x = 0; x < p.w; ++x) most = std::max<int>(most, p.At(x, y)[3]);
        if (most < least) least = most, cut = y;
    }
    for (size_t y = cut - 40; y < cut; ++y) {
        const float keep = std::min(1.0f, static_cast<float>(cut - y) / 5.0f);
        for (size_t x = 0; x < p.w; ++x) {
            uint8_t* c = p.At(x, y);
            const float a = std::max(1.0f, static_cast<float>(c[3])) / 255.0f;
            const bool of_the_name = static_cast<float>(std::min(c[0], c[2]) - c[1]) > 12.0f * a;  // its purple glow
            for (int k = 0; k < 4; ++k) c[k] = of_the_name ? 0 : static_cast<uint8_t>(static_cast<float>(c[k]) * keep);
        }
    }
    return Trim(Cut(p, 0, 0, p.w, cut));
}

int Art(const std::string& root, const std::string& language) {
    const sims2::CopyCheck c = sims2::CheckCopy(root);
    if (c.state == sims2::CopyState::NotTheGame) return out.Failed("art", "not_the_game"), 1;
    const std::string base = sims2::PackFolder(c.install, "Base");
    Send("logo", Logo(c.install, language));
    Pixels map = Read(Picture(base, "", 0xCCC9AF70));
    if (map.w > 24 && map.h > 24) Send("map", Cut(map, 12, 12, map.w - 12, map.h - 12));
    for (const auto& [name, id] : std::map<std::string, uint32_t>{{"sim1", 0xCCC30170}, {"sim2", 0xCCC30171}, {"sim3", 0xCCC30172}, {"sim4", 0xCCC30175}})
        Send(name, Trim(Read(Picture(base, "", id)), 1));
    // Section icons: four states side by side (off, normal, selected, pointed at).
    for (const auto& [name, id] : std::map<std::string, uint32_t>{{"home", 0xE9F50675}, {"packs", 0xCCC30090}, {"folder", 0xAC76E185}, {"gears", 0xE9F50665}}) {
        Pixels strip = Read(Picture(base, "", id));
        const size_t w = strip.w / 4;
        Send("icon_" + name, Trim(Cut(strip, w, 0, 2 * w, strip.h), 41));
        Send("icon_" + name + "_on", Trim(Cut(strip, 2 * w, 0, 3 * w, strip.h), 41));
    }
    out.Done("art");
    return 0;
}

// ---- Settings ----

int Settings() {
    const std::string state = StateDir();
    const auto consent = macky::shared_cache::ReadConsent(state);
    out.Line(steps::Object().Text("result", "settings")
                 .Flag("fullscreen", macky::ReadRememberedFullscreen(state) == 1)
                 .Flag("surround", sims2::Surround(UserProps(), state))
                 .Flag("share", consent == macky::shared_cache::Consent::Yes)
                 .Flag("share_asked", consent != macky::shared_cache::Consent::Unknown));
    return 0;
}
int Set(const std::string& key, bool on) {
    const std::string state = StateDir();
    const bool ok = key == "fullscreen" ? macky::WriteRememberedFullscreen(state, on)
                  : key == "surround"   ? sims2::SetSurround(UserProps(), state, on)
                  : key == "share"      ? macky::shared_cache::WriteConsent(state, on)
                                        : false;
    if (!ok) return out.Failed("set", "write_error", key), 1;
    return Settings();
}

} // namespace

int main(int argc, char** argv) {
    @autoreleasepool {
        steps::InstallStopSignals();
        const std::vector<std::string> a(argv + 1, argv + argc);
        const std::string cmd = a.empty() ? "" : a[0];
        const auto one_at_a_time = [&](const std::function<int()>& work) {
            const steps::Lock lock(StateDir() + "/preparing.lock");
            if (!lock.Held()) return out.Failed(cmd, "already_running"), 1;
            return work();
        };
        if (cmd == "scan" && a.size() == 1) return Scan();
        if (cmd == "check" && a.size() == 2) return ReportCopy(sims2::CheckCopy(a[1]), "pc"), 0;
        if (cmd == "copy" && a.size() == 4) return one_at_a_time([&] { return Copy(a[1], a[2], a[3]); });
        if (cmd == "remove" && a.size() == 2) return one_at_a_time([&] {
            const auto r = macky::install::RemoveGame(a[1], kGameId);
            if (r != macky::install::Result::Ok) return out.Failed("remove", macky::install::ResultName(r)), 1;
            return out.Done("remove"), 0;
        });
        if (cmd == "prepare" && a.size() == 2) return one_at_a_time([&] { return Prepare(a[1]); });
        if (cmd == "art" && (a.size() == 2 || a.size() == 3)) return Art(a[1], a.size() == 3 ? a[2] : "en");
        if (cmd == "settings" && a.size() == 1) return Settings();
        if (cmd == "set" && a.size() == 3 && (a[2] == "0" || a[2] == "1")) return Set(a[1], a[2] == "1");
        std::fprintf(stderr, "usage: sims2_launcher_helper scan | check <folder> | copy <root> <dest> <source> | remove <dest> |\n"
                             "       prepare <root> | art <root> [language] | settings | set <fullscreen|surround|share> <0|1>\n");
        return 64;
    }
}
