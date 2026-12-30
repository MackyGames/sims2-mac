// The Sims 2 launcher's helper: finds, checks, copies and prepares the player's copy, and reads its pictures.
// It answers with macky::steps lines (step_lines.hpp) on stdout and stops cleanly on SIGTERM, keeping what is done.
//   scan                                    every copy on this Mac         {"result":"copy", ...} each, then done
//   check <folder>                          one folder the player chose    {"result":"copy", ...}
//   copy <root> <dest> <steam|ea|disc|pc> [--move]   copies or resumes; --move only for a folder unpack filled
//   remove <dest>                           deletes a copy of ours; never the original nor the saved games
//   steps                                   what is missing before Play     {"result":"steps",...}
//   prepare [root]                          does it; the same list for this launcher and for MackyStore
//   install_tools                           opens Apple's installer of the Command Line Tools
//   update_check | update                   this app's own update (macky/app_update.hpp)
//   art <root> [language]                   {"result":"picture","name":...,"png":<base64>} each; nothing is kept on disk
//   unpack <zip> <folder>                   a .zip the player brought, into an empty folder (marked .macky-unpacked)
//   settings                                {"result":"settings", ...}
//   set <fullscreen|surround|share|reports|log|setup> <0|1>
//   set language <code|"">                  "" follows macOS
//   set root <folder|"">                    where our copy is
//   set update_channel <stable|beta>        which updates to look for
//   texts <locale folder>                   {"result":"text","key":...,"value":...} and {"result":"language",...} each
//   play [slower]                           becomes the game; slower: without what is not prepared yet
//   report <log> <zip>                      what happened the last time, to send by hand
//   failure <crash|step> <where> <code> [<log> [<detail>]] | send_reports   only with the player's yes (macky/reports.hpp)
#import <Foundation/Foundation.h>
#import <ImageIO/ImageIO.h>

#include "macky/app_update.hpp"
#include "macky/diag_export.hpp"
#include "macky/formats/dbpf.hpp"
#include "macky/game_launch.hpp"
#include "macky/image_snapshot.hpp"
#include "macky/install.hpp"
#include "macky/launcher_helper.hpp"
#include "macky/locale.hpp"
#include "macky/prepare_screen.hpp"
#include "macky/reports.hpp"
#include "macky/shared_cache.hpp"
#include "macky/step_list.hpp"
#include "macky/window_layer.hpp"
#include "sims2/language.hpp"
#include "sims2/launcher_data.hpp"
#include "sims2/steam_guest.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <thread>

namespace fs = std::filesystem;
namespace steps = macky::steps;

namespace {

constexpr const char* kGameId = "sims2-mac";
steps::Writer out;

std::string StateDir() {
    const std::string dir = macky::game::StateDir(macky::game::HomeDir(), "TheSims2");
    std::error_code ec;
    fs::create_directories(dir + "/prepare", ec);  // where the lock lives
    return dir;
}
std::string UserProps() { return macky::game::HomeDir() + "/Documents/Games/The Sims 2/Config/userProps.xml"; }
std::string AppBundle() {
    return fs::path(NSBundle.mainBundle.executablePath.stringByResolvingSymlinksInPath.UTF8String)
        .parent_path()
        .parent_path()
        .parent_path()
        .string();
}

// ---- Copies ----

void ReportCopy(const sims2::CopyCheck& c, const std::string& source) {
    steps::Object o;
    o.Text("result", "copy").Text("state", sims2::CopyStateName(c.state));
    if (c.state != sims2::CopyState::NotTheGame) {
        macky::install::Tree tree;
        macky::install::Marker marker;
        const bool ours = macky::install::ReadMarker(c.install.game_root, &marker) && marker.game_id == kGameId;
        macky::install::ListTree(c.install.game_root, &tree);
        // Steam's own folder is played where Steam put it: nothing is copied, and nothing there is ours to delete.
        const bool in_place = !ours && c.install.kind == sims2::SourceKind::Steam && c.install.game_root.find("/steamapps/common/") != std::string::npos;
        o.Flag("in_place", in_place);
        o.Text("source", ours ? marker.source : in_place ? "steam" : source).Text("root", c.install.game_root).Text("exe", c.install.exe_path);
        o.Flag("known", c.known_exe).Number("bytes", tree.bytes).List("packs", c.packs);
        o.Flag("installed", ours && marker.complete).Flag("unfinished", ours && !marker.complete);
        o.Text("origin", ours ? marker.origin : "");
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

// Unpack leaves it in the folder it filled: only what we unpacked ourselves may be moved instead of copied.
constexpr const char* kUnpackedMarker = ".macky-unpacked";

// Whether `path` is that folder or lies at most three folders under it (the game is up to two folders deep).
bool IsInsideUnpacked(const std::string& path) {
    std::error_code ec;
    fs::path p = fs::weakly_canonical(path, ec);
    if (ec) p = fs::path(path);
    for (int up = 0; up <= 3 && !p.empty(); ++up) {
        if (fs::is_regular_file(p / kUnpackedMarker, ec)) return true;
        if (p == p.parent_path()) break;
        p = p.parent_path();
    }
    return false;
}

int Copy(const std::string& root, const std::string& dest, const std::string& source, bool move) {
    const sims2::CopyCheck c = sims2::CheckCopy(root);
    if (c.state != sims2::CopyState::Ok) return out.Failed("copy", sims2::CopyStateName(c.state)), 1;
    std::string current;
    macky::helper::SetValue(StateDir(), "root", dest);  // from the first byte: an unfinished copy is found again
    const auto progress = [&](const macky::install::Progress& p) {
        current = p.current;
        out.Running("copy", p.done, p.total, p.current);
        return !steps::StopRequested();
    };
    const macky::install::Marker marker{kGameId, source, c.install.game_root, false};
    // Moving is only for a folder we unpacked from the player's .zip; the player's own folders are always copied.
    const bool may_move = move && IsInsideUnpacked(c.install.game_root);
    const auto r = may_move ? macky::install::MoveGame(c.install.game_root, dest, marker, progress)
                            : macky::install::CopyGame(c.install.game_root, dest, marker, progress);
    if (may_move) {
        std::error_code ec;
        fs::remove(fs::path(dest) / kUnpackedMarker, ec);  // our copy is not something unpacked to move again
    }
    if (r == macky::install::Result::Ok) return out.Done("copy"), 0;
    if (r == macky::install::Result::Cancelled) return out.Cancelled("copy"), 2;
    out.Failed("copy", macky::install::ResultName(r), current);
    return 1;
}

// A .zip is unpacked by macOS' own tool, which never writes outside the folder.
int Unpack(const std::string& zip, const std::string& folder) {
    std::error_code ec;
    if (fs::exists(folder, ec) && !fs::is_empty(folder, ec)) return out.Failed("unpack", "not_empty"), 1;
    fs::create_directories(folder, ec);
    out.Running("unpack");
    NSTask* task = [NSTask new];
    task.executableURL = [NSURL fileURLWithPath:@"/usr/bin/ditto"];
    task.arguments = @[ @"-x", @"-k", @(zip.c_str()), @(folder.c_str()) ];
    task.standardOutput = NSFileHandle.fileHandleWithNullDevice;
    task.standardError = NSFileHandle.fileHandleWithNullDevice;
    task.standardInput = NSFileHandle.fileHandleWithNullDevice;  // a password is not asked for: it fails
    if (![task launchAndReturnError:nil]) return out.Failed("unpack", "cannot_start"), 1;
    while (task.running) {
        if (steps::StopRequested()) {
            [task terminate];
            [task waitUntilExit];
            fs::remove_all(folder, ec);
            return out.Cancelled("unpack"), 2;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
    if (task.terminationStatus != 0) {
        const bool full = macky::install::FreeSpace(folder) < 100'000'000;
        fs::remove_all(folder, ec);
        return out.Failed("unpack", full ? "no_space" : "bad_zip"), 1;
    }
    if (!(std::ofstream(fs::path(folder) / kUnpackedMarker) << "sims2-mac\n")) return out.Failed("unpack", "cannot_write"), 1;
    return out.Done("unpack"), 0;
}

// ---- Preparing ----

// The same values as the game's own preparation (src/main.cpp): both must agree on the module.
// false: Steam's code can be read only after Steam has approved the first start; that start goes without the module.
bool ModuleOptions(const sims2::CopyCheck& c, macky::prepare::Options& o) {
    const std::string state = StateDir();
    macky::prepare::ScreenParams p;
    p.game_id = "TheSims2";
    p.log_tag = "[TheSims2]";
    p.exe_path = c.install.exe_path;
    p.state_dir = state;
    p.local_coverage_dir = state + "/" + sims2::CoverageDirName(c.exe_sha256);
    p.module_path = state + "/" + sims2::NativeModuleName(c.exe_sha256);
    const sims2::KnownExe* known = sims2::FindKnownExe(c.exe_sha256);
    const bool steam_exe = known && known->kind == sims2::SourceKind::Steam;
    const bool dev_securom = known && known->kind == sims2::SourceKind::Disc;
    if (steam_exe) {
        p.image_snapshot = macky::DecryptedSnapshotPath(state, c.exe_sha256);
    } else if (dev_securom) {
        p.recomp_args = {"--lift-section", ".securom"};
    } else {
        p.whole_program = true;
        p.recomp_args = {"--static"};
    }
    std::string why;
    return macky::prepare::PrepareOptions(p, o, why);
}

steps::StepEnd Translate(const sims2::CopyCheck& c, const steps::Report& report) {
    using steps::StepEnd;
    macky::prepare::Options o;
    if (!ModuleOptions(c, o)) return StepEnd::Ok();
    macky::prepare::Preparer prep(o);
    const macky::prepare::Plan plan = prep.Evaluate();
    if (plan.tools_missing) return StepEnd::Fail("tools_missing");
    if (!plan.must_wait) return StepEnd::Ok();
    if (!prep.Start()) return StepEnd::Fail("cannot_start");
    for (;;) {
        const macky::prepare::Progress now = prep.Poll();
        if (steps::StopRequested()) return prep.Cancel(), StepEnd::Stop();  // finished parts stay on disk
        if (now.finished) {
            if (!now.success) return StepEnd::Fail("build_failed", now.error);
            break;
        }
        if (now.stage == macky::prepare::Stage::Compiling) report(now.done, now.total, "");
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
    return prep.Finish() ? StepEnd::Ok() : StepEnd::Fail("build_failed");
}

// Steam's copy is played where Steam put it, so MackyStore can prepare it without asking anything. Any other copy is
// chosen, and copied, in the game's own launcher.
std::string CopyInSteam() {
    for (const auto& i : sims2::DetectInstalls())
        if (i.kind == sims2::SourceKind::Steam && sims2::CheckCopy(i.game_root).state == sims2::CopyState::Ok) return i.game_root;
    return "";
}

// What is missing before Play (macky/step_list.hpp): the same list for this launcher and for MackyStore. The state of
// each one is what is on disk, so there is nothing to keep up to date by hand.
steps::StepList Steps(std::string root) {
    if (root.empty()) root = macky::helper::Value(StateDir(), "root");
    // Checked once: reading the exe takes a moment.
    const auto copy = std::make_shared<sims2::CopyCheck>(root.empty() ? sims2::CopyCheck{} : sims2::CheckCopy(root));
    const auto ok = [copy] { return copy->state == sims2::CopyState::Ok; };
    steps::StepList list(StateDir() + "/prepare");
    list.Add({"copy", {}, ok, [copy, ok](const steps::Report&) {
        if (ok()) return steps::StepEnd::Ok();
        if (copy->state != sims2::CopyState::NotTheGame) return steps::StepEnd::Fail(copy->state == sims2::CopyState::Incomplete ? "copy_incomplete" : "copy_unsupported");
        const std::string steam = CopyInSteam();
        if (steam.empty()) return steps::StepEnd::Fail("copy_missing");
        *copy = sims2::CheckCopy(steam);
        macky::helper::SetValue(StateDir(), "root", steam);
        macky::helper::SetValue(StateDir(), "setup", "1");  // the launcher opens on Play
        return steps::StepEnd::Ok();
    }});
    // Without the first start of a Steam copy there is nothing to translate yet, so nothing to ask Apple's tools for.
    const auto later = [copy, ok] { macky::prepare::Options o; return ok() && !ModuleOptions(*copy, o); };
    steps::Step tools = macky::helper::ToolsStep();
    tools.present = [there = tools.present, later] { return there() || later(); };
    list.Add(tools);
    // Steam copies need Valve's signed Windows steamclient.dll (downloaded from Valve's public CDN if not already cached).
    const auto is_steam = [copy, ok] { return ok() && copy->install.kind == sims2::SourceKind::Steam; };
    steps::Step steam_client = macky::helper::SteamClientStep(/*require_64bit=*/false);
    steam_client.present = [there = steam_client.present, is_steam] { return !is_steam() || there(); };
    list.Add(std::move(steam_client));
    list.Add({"translate", {}, [copy, ok, later] {
        if (!ok()) return false;
        if (later()) return true;
        macky::prepare::Options o;
        ModuleOptions(*copy, o);
        const auto plan = macky::prepare::Preparer(o).Evaluate();
        return !plan.must_wait && !plan.tools_missing;
    }, [copy](const steps::Report& report) { return Translate(*copy, report); }});
    return list;
}

int Prepare(const std::string& root) {
    const sims2::CopyCheck c = root.empty() ? sims2::CopyCheck{} : sims2::CheckCopy(root);
    macky::prepare::Options o;
    if (c.state == sims2::CopyState::Ok) out.Line(steps::Object().Text("result", "prepare").Text("mode", ModuleOptions(c, o) ? "ready" : "after_first_start"));
    return static_cast<int>(Steps(root).Run(out));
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
    // The small icon the catalog puts on what each pack brought; the last pack of the copy has all of them.
    const std::vector<std::pair<const char*, uint32_t>> packs = {
        {"EP1", 0xABBB0001}, {"EP2", 0xABBB0002}, {"EP3", 0xABBB0003}, {"SP1", 0xABBB0004}, {"SP2", 0xABBB0005},
        {"EP4", 0xABBB0006}, {"EP5", 0xABBB0007}, {"SP4", 0xABBB0008}, {"SP5", 0xABBB0009}, {"EP6", 0xABBB000A},
        {"SP6", 0xABBB000B}, {"EP7", 0xABBB000D}, {"EP8", 0xABBB0010}, {"EP9", 0xABBB0011}};
    if (!c.packs.empty()) {
        const std::string newest = sims2::PackFolder(c.install, c.packs.back());
        for (const auto& [name, id] : packs) {
            Pixels p = Read(Picture(newest, "", id));
            for (size_t i = 0; i + 3 < p.rgba.size(); i += 4)  // one of them has magenta where it should be clear
                if (p.rgba[i] > 240 && p.rgba[i + 1] < 16 && p.rgba[i + 2] > 240) std::fill_n(p.rgba.begin() + static_cast<long>(i), 4, uint8_t{0});
            Send(name, std::move(p));
        }
    }
    out.Done("art");
    return 0;
}

// ---- Settings ----

macky::locale::Resolution Language() {
    // A language the game does not have gives English: the launcher shows the list anyway.
    auto r = macky::locale::Resolve(macky::locale::SystemPreferredLanguages(), sims2::SupportedCodes(), macky::locale::ReadSavedLanguage(StateDir()));
    if (r.code.empty()) r.code = r.suggested.empty() ? "en" : r.suggested;
    return r;
}

int Settings() {
    const std::string state = StateDir();
    const std::string app = AppBundle();
    const auto language = Language();
    const auto consent = macky::shared_cache::ReadConsent(state);
    out.Line(steps::Object().Text("result", "settings")
                 .Flag("fullscreen", macky::ReadRememberedFullscreen(state) == 1)
                 .Flag("surround", sims2::Surround(UserProps(), state))
                 .Flag("share", consent == macky::shared_cache::Consent::Yes)
                 .Flag("share_asked", consent != macky::shared_cache::Consent::Unknown)
                 .Flag("reports", macky::reports::Enabled(state))
                 .Text("last_report", macky::reports::LastSent(state))
                 .Flag("log", macky::helper::Value(state, "log") != "0")
                 .Flag("setup", macky::helper::Value(state, "setup") == "1")
                 .Text("root", macky::helper::Value(state, "root"))
                 .Text("state_dir", state)
                 .Text("language", language.code)
                 .Text("language_choice", language.source == "saved" ? language.code : "")
                 .Text("update_channel", macky::update::ChannelName(macky::update::ReadChannel(state, macky::update::DefaultChannel(app))))
                 .Flag("updates_enabled", macky::update::Configured(app)));
    return 0;
}
int Set(const std::string& key, bool on) {
    const std::string state = StateDir();
    const bool ok = key == "fullscreen" ? macky::WriteRememberedFullscreen(state, on)
                  : key == "surround"   ? sims2::SetSurround(UserProps(), state, on)
                  : key == "share"      ? macky::shared_cache::WriteConsent(state, on)
                  : key == "reports"    ? macky::reports::SetEnabled(state, on)
                  : key == "setup"      ? macky::helper::SetValue(state, "setup", on ? "1" : "0")
                  : key == "log"        ? macky::helper::SetValue(state, "log", on ? "1" : "0")
                                        : false;
    if (!ok) return out.Failed("set", "write_error", key), 1;
    return Settings();
}

int SetText(const std::string& key, const std::string& value) {
    const std::string state = StateDir();
    bool ok = false;
    if (key == "root") ok = macky::helper::SetValue(state, "root", value);
    if (key == "language") {
        std::error_code ec;
        ok = value.empty() ? (fs::remove(state + "/idioma.cfg", ec), !ec) : sims2::Find(value) && macky::locale::WriteSavedLanguage(state, value);
    }
    if (key == "update_channel") {
        ok = (value == "stable" || value == "beta") && macky::update::WriteChannel(state, macky::update::ChannelFromText(value));
    }
    if (!ok) return out.Failed("set", "write_error", key), 1;
    return Settings();
}

int Report(const std::string& log, const std::string& zip) {
    const std::string state = StateDir();
    const sims2::CopyCheck c = sims2::CheckCopy(macky::helper::Value(state, "root"));
    macky::diag::Options o;
    o.app_name = "TheSims2";
    o.exe_path = c.install.exe_path;
    o.shader_cache_dir = state + "/shader_cache";
    o.coverage_dir = state + "/" + sims2::CoverageDirName(c.exe_sha256);
    o.log_path = log;
    o.extra_info.push_back({"copy", sims2::CopyStateName(c.state)});
    for (const auto& p : c.packs) o.extra_info.push_back({"pack", p});
    return macky::helper::Report(out, o, zip);
}

macky::reports::Options FailureReports() {
    macky::reports::Options o;
    o.game_id = kGameId;
    // The helper is not the app's main program, so its own bundle has no version.
    const auto contents = fs::path(NSBundle.mainBundle.executablePath.stringByResolvingSymlinksInPath.UTF8String).parent_path().parent_path();
    NSDictionary* info = [NSDictionary dictionaryWithContentsOfFile:@((contents / "Info.plist").c_str())];
    if (NSString* version = info[@"CFBundleShortVersionString"]) o.app_version = version.UTF8String;
    o.exe_path = sims2::CheckCopy(macky::helper::Value(StateDir(), "root")).install.exe_path;
    o.state_dir = StateDir();
    const char* test = std::getenv("SIMS2_REPORTS_URL");  // tests: a local Worker
    o.endpoint_url = test && *test ? test : "https://macky-cache.mackygames.workers.dev";
    return o;
}

// Becomes the game. `slower`: without waiting for the preparation.
int Play(bool slower) {
    const std::string game = fs::path(NSBundle.mainBundle.executablePath.stringByResolvingSymlinksInPath.UTF8String).parent_path().parent_path().string() + "/MacOS/TheSims2";
    sims2::ApplySurroundDefault(UserProps(), StateDir());
    // Development only: what launch.cfg names (exe=, native_module=), over the copy the game finds by itself.
    const char* dev = std::getenv("SIMS2_DEV_RUN");
    if (dev && std::string(dev) == "1") return ::execl(game.c_str(), game.c_str(), nullptr), 1;
    const sims2::CopyCheck c = sims2::CheckCopy(macky::helper::Value(StateDir(), "root"));
    if (c.state != sims2::CopyState::Ok || (!slower && !Steps("").Pending().empty())) return out.Failed("play", "not_ready"), static_cast<int>(macky::helper::PlayRefused::NotReady);
    ::setenv("SIMS2_GAME_DIR", c.install.game_root.c_str(), 1);
    ::execl(game.c_str(), game.c_str(), "--exe", c.install.exe_path.c_str(), slower ? "--no-prepare" : nullptr, nullptr);
    return out.Failed("play", "cannot_start"), 1;
}

} // namespace

int main(int argc, char** argv) {
    @autoreleasepool {
        steps::InstallStopSignals();
        const std::vector<std::string> a(argv + 1, argv + argc);
        const std::string cmd = a.empty() ? "" : a[0];
        const auto one_at_a_time = [&](const std::function<int()>& work) {
            const steps::Lock lock(StateDir() + "/prepare/preparing.lock");
            if (!lock.Held()) return out.Failed(cmd, "already_running"), 1;
            return work();
        };
        if (cmd == "scan" && a.size() == 1) return Scan();
        if (cmd == "check" && a.size() == 2) return ReportCopy(sims2::CheckCopy(a[1]), "pc"), 0;
        if (cmd == "copy" && (a.size() == 4 || (a.size() == 5 && a[4] == "--move")))
            return one_at_a_time([&] { return Copy(a[1], a[2], a[3], a.size() == 5); });
        if (cmd == "remove" && a.size() == 2) return one_at_a_time([&] {
            const auto r = macky::install::RemoveGame(a[1], kGameId);
            if (r != macky::install::Result::Ok) return out.Failed("remove", macky::install::ResultName(r)), 1;
            return out.Done("remove"), 0;
        });
        if (cmd == "steps" && a.size() == 1) return out.Line(Steps("").Describe()), 0;
        if (cmd == "prepare" && a.size() <= 2) return Prepare(a.size() == 2 ? a[1] : "");  // two at once: one works, the other follows it
        if (cmd == "install_tools" && a.size() == 1) return macky::helper::InstallTools(out);
        if ((cmd == "update_check" || cmd == "update") && a.size() == 1) {
            const auto o = macky::update::OptionsOf(AppBundle(), StateDir() + "/update");
            return cmd == "update" ? macky::update::InstallCommand(out, o) : macky::update::CheckCommand(out, o);
        }
        if (cmd == "art" && (a.size() == 2 || a.size() == 3)) return Art(a[1], a.size() == 3 ? a[2] : "en");
        if (cmd == "unpack" && a.size() == 3) return one_at_a_time([&] { return Unpack(a[1], a[2]); });
        if (cmd == "texts" && a.size() == 2)
            return macky::helper::Texts(out, {{a[1] + "/macky", a[1]}, {"macky.launcher.", "sims2.launcher."}, Language().code, sims2::SupportedCodes()});
        if (cmd == "report" && a.size() == 3) return Report(a[1], a[2]);
        if (cmd == "failure" || cmd == "send_reports") return macky::reports::Command(out, FailureReports(), a);
        if (cmd == "play" && (a.size() == 1 || (a.size() == 2 && a[1] == "slower"))) return Play(a.size() == 2);
        if (cmd == "settings" && a.size() == 1) return Settings();
        if (cmd == "set" && a.size() == 3 && (a[1] == "language" || a[1] == "root" || a[1] == "update_channel")) return SetText(a[1], a[2]);
        if (cmd == "set" && a.size() == 3 && (a[2] == "0" || a[2] == "1")) return Set(a[1], a[2] == "1");
        std::fprintf(stderr, "usage: sims2_launcher_helper scan | check <folder> | copy <root> <dest> <source> | remove <dest> |\n"
                             "       steps | prepare [root] | install_tools | update_check | update | art <root> [language] | unpack <zip> <folder> | settings |\n"
                             "       set <fullscreen|surround|share|reports|log|setup> <0|1> | set <language|root> <value> | set update_channel <stable|beta> | texts <folder> |\n"
                             "       play [slower] | report <log> <zip> | failure <crash|step> <where> <code> [<log> [<detail>]] | send_reports\n");
        return 64;
    }
}
