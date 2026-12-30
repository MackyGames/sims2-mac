#include <SDL2/SDL.h>

#include "macky/close_request.hpp"
#include "macky/d3d9.hpp"
#include "macky/dev_console.hpp"
#include "macky/guion.hpp"
#include "macky/diag_export.hpp"
#include "macky/shared_cache.hpp"
#include "macky/dsound.hpp"
#include "macky/host_cursor.hpp"
#include "macky/host_dialog.hpp"
#include "macky/loading_overlay.hpp"
#include "macky/locale.hpp"
#include "macky/pe_loader.hpp"
#include "macky/win32_keyboard.hpp"
#include "macky/win32_system.hpp"
#include "macky/direct_present.hpp"
#include "macky/present_fit.hpp"
#include "macky/window_layer.hpp"
#include "macky/window_size.hpp"
#include "macky/win32_vfs.hpp"
#include "macky/x86_hybrid.hpp"
#include "sims2/delete_key.hpp"
#include "sims2/language.hpp"
#include "sims2/steam_guest.hpp"
#include "macky/image_snapshot.hpp"
#include "macky/game_sources.hpp"
#include "sims2/shader_prep.hpp"
#include "sims2/sources.hpp"
#include "macky/boot_screen.hpp"
#include "macky/boot_screen_d3d9.hpp"
#include "macky/close_flow.hpp"
#include "macky/game_launch.hpp"
#include "macky/prepare_screen.hpp"
#include "macky/sdl_cursor.hpp"
#include "macky/steam_bridge/steamclient_fetch.hpp"
#include "macky/steam_bridge/steamclient_x86.hpp"
#include "macky/x86_game_host.hpp"
#include "sims2/boot_style.hpp"
#include "sims2/loading_jokes.hpp"

#include <fcntl.h>
#include <sys/resource.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <climits>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;

namespace {

// shared-cache Worker (Cloudflare account "mackygames"). Override with cache_url= in launch.cfg (empty = off).
// On since 2026-12-10 (Esteban): each player still chooses once in the consent dialog; macky-core's
// cache-import workflow imports the uploads daily.
constexpr const char* kDefaultSharedCacheUrl = "https://macky-cache.mackygames.workers.dev";
// Ed25519 public key (64 hex) that signs the seed packages (macky_seed public-key).
constexpr const char* kSeedPublicKeyHex = "82898c3481bd460fc1abd2ff06d8f6a2bd39dc8e52eac821bff8788dd03ea859";

// The user's copy: SIMS2_GAME_DIR, then any EA App bottle, then any Steam library (sims2/sources.hpp,
// docs/fuentes-del-juego.md). Discs are listed by DetectInstalls but hold no runnable game folder yet.
std::string DetectUserGameRoot() {
    for (const auto& in : sims2::DetectInstalls()) {
        if (in.kind != sims2::SourceKind::Disc) return in.game_root;
    }
    return {};
}

// Fallback executables when neither --exe nor launch.cfg exe= names one: the Steam copy's exe first,
// then the EA App one (the order of the old hard-coded list).
std::vector<std::string> DetectExeCandidates() {
    std::vector<std::string> steam, ea;
    for (const auto& in : sims2::DetectInstalls()) {
        if (in.kind == sims2::SourceKind::Steam) steam.push_back(in.exe_path);
        if (in.kind == sims2::SourceKind::EaApp) ea.push_back(in.exe_path);
    }
    steam.insert(steam.end(), ea.begin(), ea.end());
    return steam;
}

// Window size, which is also the virtual desktop the game sees (GetSystemMetrics, GetMonitorInfo,
// IDirect3D9::GetAdapterDisplayMode / EnumAdapterModes): the shape of the area native full screen uses on the
// display the window opens on (the screen, or the part below a MacBook Pro's notch; macky::present::
// PickWindowSizeForDisplay), as large as fits its usable area, at most 1920 px wide so the 32-bit engine gets
// a mode it already knows how to budget. No bars, in a window or in full screen: the back buffer has that shape.
constexpr uint32_t kMaxWindowWidth = 1920;

// The engine reopens at the resolution saved in userProps.xml (activeDeviceDisplayMode
// "WxHxBPPxHz"). When the Mac's primary display changes (MacBook 16:10 -> external 16:9 monitor or
// TV), the saved mode no longer matches the virtual desktop we expose, so it is rewritten to the
// new window size before the engine starts. Mac adaptation: the window *is* the desktop here.
// Only that value changes (CRLF and every other byte stay); the write is atomic with a .bak.
void SyncUserPropsDisplayMode(const std::string& path, uint32_t width, uint32_t height) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return; // first launch: the engine creates it with the mode it picks
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    in.close();
    const size_t key = text.find("key=\"activeDeviceDisplayMode\"");
    if (key == std::string::npos) return;
    const size_t open_tag = text.rfind('<', key);
    const size_t value_begin = text.find('>', key);
    if (open_tag == std::string::npos || text.compare(open_tag, 10, "<AnyString") != 0 || value_begin == std::string::npos) return;
    const size_t value_end = text.find("</AnyString>", value_begin);
    if (value_end == std::string::npos) return;
    const std::string value = text.substr(value_begin + 1, value_end - value_begin - 1);
    unsigned saved_w = 0, saved_h = 0;
    int consumed = 0;
    if (std::sscanf(value.c_str(), "%ux%u%n", &saved_w, &saved_h, &consumed) != 2 || saved_w == 0 || saved_h == 0) {
        std::cerr << "[TheSims2] userProps.xml: activeDeviceDisplayMode unreadable (\"" << value << "\"), left untouched\n";
        return;
    }
    if (saved_w == width && saved_h == height) return;
    std::string suffix = value.substr(static_cast<size_t>(consumed)); // "x32x60": depth and refresh stay
    if (suffix.empty()) suffix = "x32x60";
    const std::string updated = text.substr(0, value_begin + 1) + std::to_string(width) + "x" + std::to_string(height) +
                                suffix + text.substr(value_end);
    if (!macky::game::WriteFileAtomic(path, updated)) {
        std::cerr << "[TheSims2] userProps.xml: could not update activeDeviceDisplayMode: " << std::strerror(errno) << "\n";
        return;
    }
    std::cout << "[TheSims2] display changed: activeDeviceDisplayMode " << saved_w << "x" << saved_h << " -> "
              << width << "x" << height << "\n";
}

// Largest rectangle with the game's aspect ratio, centered in the window (pillarbox/letterbox).
struct Viewport {
    float x, y, w, h;
};

Viewport FitViewport(float win_w, float win_h, float game_w, float game_h) {
    const float scale = std::min(win_w / game_w, win_h / game_h);
    const float w = game_w * scale, h = game_h * scale;
    return {(win_w - w) * 0.5f, (win_h - h) * 0.5f, w, h};
}

// Part of the game's back buffer that its window covers. This rule is Sims 2's own, not Direct3D 9's: it is
// the engine's window-fit code (0x696200; compare 0x696231, `lea edi,[eax-0xa]` at 0x696235 and 0x696244,
// hard-coded 10 px against the work area from GetMonitorInfo), so the margin stays here and not in macky-core.
// Sims 2 sizes its window in 0x696200:
// when the requested size is >= the monitor work area it shrinks it to work area - 10 px and
// centers it (`lea edi, [eax-0xa]` at 0x696235). The virtual desktop is the Mac window's size and
// the engine runs at that same resolution, so its window ends up 10 px smaller while the
// fullscreen device keeps the full-size back buffer: the UI and the scene (laid out in the client
// area) cover only the top-left (w-10) x (h-10), and the right and bottom 10 px keep the clear
// colour (0x404080). A real fullscreen D3D9 device resizes its window to the back buffer; until
// macky-core does, the host shows (and maps the mouse to) just that client area.
// The Steam build (Legacy Collection) has no such margin: it runs windowed, sizes the window to the whole
// desktop (MoveWindow at 0xa0155b1f) and asks for a back buffer of the window's client area (0x0).
constexpr uint32_t kWorkAreaMargin = 10u;

struct GameContent {
    uint32_t w, h;
};

GameContent GameContentSize(uint32_t frame_w, uint32_t frame_h, uint32_t desktop_w, uint32_t desktop_h, uint32_t margin) {
    const auto client = [margin](uint32_t frame, uint32_t desktop) {
        return (frame >= desktop && desktop > margin) ? std::min(frame, desktop - margin) : frame;
    };
    return {client(frame_w, desktop_w), client(frame_h, desktop_h)};
}

// Where the game's client area goes in a `win_w` x `win_h` surface. A cropped full-desktop frame
// fills it edge to edge (its aspect differs from the window's by well under 1 %); anything else
// keeps its aspect ratio, pillarboxed or letterboxed.
Viewport GameViewport(float win_w, float win_h, GameContent gc, uint32_t frame_w, uint32_t frame_h) {
    if (gc.w != frame_w || gc.h != frame_h) return {0.0f, 0.0f, win_w, win_h};
    return FitViewport(win_w, win_h, static_cast<float>(gc.w), static_cast<float>(gc.h));
}

using macky::RegSetDword;
using macky::RegSetSz;

void SeedSims2Registry(const std::string& game_root, bool is_uc, const sims2::RegistryLanguage& lang) {
    // Absent on a real install too: 0xeff200 only opens it to read StagingDir (AGENTS.md, Findings,
    // "`Region` and `The Sims 2 SE` registry"). Declared so the dev console does not list it as pending.
    macky::Win32Registry::Instance().ExpectAbsent("HKLM\\SOFTWARE\\EA GAMES\\The Sims 2 SE");
    auto open_create = [](const std::string& subkey, macky::HKEY& out_hk) -> bool {
        macky::DWORD disp = 0;
        return macky::RegCreateKeyExA(
                   macky::HKEY_LOCAL_MACHINE,
                   subkey.c_str(),
                   0,
                   nullptr,
                   macky::REG_OPTION_NON_VOLATILE,
                   macky::KEY_ALL_ACCESS,
                   nullptr,
                   &out_hk,
                   &disp) == 0;
    };

    const std::string base_dir = is_uc ? "C:\\Double Deluxe\\Base\\" : "C:\\Base\\";
    const std::string sp9_dir = is_uc ? "C:\\Fun with Pets\\SP9\\" : "C:\\EP9\\";
    const std::string sp9_exe = sp9_dir + "TSBin\\Sims2EP9.exe";
    const std::string base_exe = base_dir + "TSBin\\Sims2.exe";

    macky::HKEY hk = nullptr;
    if (open_create("SOFTWARE\\EA GAMES\\The Sims 2", hk)) {
        RegSetSz(hk, "Install Dir", base_dir);
        RegSetSz(hk, "DisplayName", "The Sims 2");
        RegSetSz(hk, "Language", lang.language);
        RegSetSz(hk, "Locale", lang.locale);
        RegSetSz(hk, "Suppression Exe", "");
        // Same value as a real Ultimate Collection install (EA App bottle). The engine (vtable
        // 0x12df270 -> 0x10a0ac0) maps only regional SKUs ("14917", "14917HU", "14917TH",
        // "MXHG...") to codes 1..7; anything else, this one included, gives 0 like a missing value.
        RegSetSz(hk, "Region", "14726");
        RegSetSz(hk, "EPsInstalled",
                 "Sims2EP1.exe,Sims2EP2.exe,Sims2EP3.exe,Sims2SP1.exe,Sims2SP2.exe,"
                 "Sims2EP4.exe,Sims2EP5.exe,Sims2SP4.exe,Sims2SP5.exe,Sims2EP6.exe,"
                 "Sims2SP6.exe,,Sims2EP7.exe,Sims2SP7.exe,Sims2SP8.exe,Sims2EP8.exe,Sims2EP9.exe");
        macky::RegCloseKey(hk);
    }
    if (open_create("SOFTWARE\\EA GAMES\\The Sims 2\\1.0", hk)) {
        RegSetDword(hk, "Language", lang.index);
        RegSetSz(hk, "LanguageName", lang.base_name);
        RegSetSz(hk, "DisplayName", "The Sims 2");
        macky::RegCloseKey(hk);
    }
    if (open_create("SOFTWARE\\EA GAMES\\The Sims 2 Mansion and Garden Stuff", hk)) {
        RegSetSz(hk, "Install Dir", sp9_dir);
        RegSetSz(hk, "DisplayName", "The Sims 2 Mansion and Garden Stuff");
        RegSetSz(hk, "Language", lang.language);
        RegSetSz(hk, "Suppression Exe", "");
        macky::RegCloseKey(hk);
    }
    if (open_create("SOFTWARE\\EA GAMES\\The Sims 2 Mansion and Garden Stuff\\1.0", hk)) {
        RegSetDword(hk, "Language", lang.index);
        RegSetSz(hk, "LanguageName", lang.name);
        RegSetSz(hk, "DisplayName", "The Sims 2 Mansion and Garden Stuff");
        macky::RegCloseKey(hk);
    }

    if (open_create("SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\Sims2.exe", hk)) {
        RegSetSz(hk, "", base_exe);
        RegSetSz(hk, "Path", base_dir);
        RegSetDword(hk, "Installed", 1);
        RegSetSz(hk, "Game Registry", "SOFTWARE\\EA GAMES\\The Sims 2");
        macky::RegCloseKey(hk);
    }

    struct PackEntry {
        const char* exe;
        const char* uc_posix;
        const char* uc_win;
        const char* leg_rel;
    };
    static constexpr PackEntry kPacks[] = {
        {"Sims2EP1.exe", "University Life/EP1", "University Life\\EP1", "EP1"},
        {"Sims2EP2.exe", "Double Deluxe/EP2",   "Double Deluxe\\EP2",   "EP2"},
        {"Sims2EP3.exe", "Best of Business/EP3","Best of Business\\EP3","EP3"},
        {"Sims2EP4.exe", "Fun with Pets/EP4",   "Fun with Pets\\EP4",   "EP4"},
        {"Sims2EP5.exe", "Seasons",             "Seasons",              "EP5"},
        {"Sims2EP6.exe", "Bon Voyage",          "Bon Voyage",           "EP6"},
        {"Sims2EP7.exe", "Free Time",           "Free Time",            "EP7"},
        {"Sims2EP8.exe", "Apartment Life",      "Apartment Life",       "EP8"},
        {"Sims2EP9.exe", "Fun with Pets/SP9",   "Fun with Pets\\SP9",   "EP9"},
        {"Sims2SP1.exe", "Fun with Pets/SP1",   "Fun with Pets\\SP1",   "SP1"},
        {"Sims2SP2.exe", "Glamour Life Stuff",  "Glamour Life Stuff",   "SP2"},
        {"Sims2SP4.exe", "Double Deluxe/SP4",   "Double Deluxe\\SP4",   "SP4"},
        {"Sims2SP5.exe", "Best of Business/SP5","Best of Business\\SP5","SP5"},
        {"Sims2SP6.exe", "University Life/SP6", "University Life\\SP6", "SP6"},
        {"Sims2SP7.exe", "Best of Business/SP7","Best of Business\\SP7","SP7"},
        {"Sims2SP8.exe", "University Life/SP8", "University Life\\SP8", "SP8"},
    };
    std::error_code ec;
    for (const auto& p : kPacks) {
        const char* rel_posix = is_uc ? p.uc_posix : p.leg_rel;
        const char* rel_win = is_uc ? p.uc_win : p.leg_rel;
        if (!game_root.empty() && !fs::exists(game_root + "/" + rel_posix, ec) && std::strcmp(p.exe, "Sims2EP9.exe") != 0) {
            continue;
        }
        const std::string dir_win = std::string("C:\\") + rel_win + "\\";
        const std::string exe_win = dir_win + "TSBin\\" + p.exe;
        if (open_create(std::string("SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\") + p.exe, hk)) {
            RegSetSz(hk, "", (std::strcmp(p.exe, "Sims2EP9.exe") == 0) ? sp9_exe : exe_win);
            RegSetSz(hk, "Path", dir_win);
            RegSetDword(hk, "Installed", 1);
            RegSetSz(hk, "Game Registry", "SOFTWARE\\EA GAMES\\The Sims 2");
            macky::RegCloseKey(hk);
        }
    }
}

} // namespace

int main(int argc, char** argv) {
    bool smoke_test = false;
    bool run_full_hybrid = false;
    bool skip_intro = false;
    uint64_t max_steps_override = 0;
    std::string exe_override;
    std::string native_module; // macky_recomp output for this exe (AOT ARM64)
    bool no_prepare = false;
    bool coverage_cfg = false;
    bool no_native_module = false; // --no-native-module / --native-module none: interpreter only
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--smoke-test") == 0) {
            smoke_test = true;
        } else if (std::strcmp(argv[i], "--run-full-hybrid") == 0) {
            run_full_hybrid = true;
        } else if (std::strcmp(argv[i], "--skip-intro") == 0) {
            skip_intro = true;
        } else if (std::strcmp(argv[i], "--exe") == 0 && i + 1 < argc) {
            exe_override = argv[++i];
        } else if (std::strcmp(argv[i], "--native-module") == 0 && i + 1 < argc) {
            native_module = argv[++i];
            if (native_module == "none") no_native_module = true; // control run: ignore native_module= of launch.cfg
        } else if (std::strcmp(argv[i], "--no-prepare") == 0) {
            no_prepare = true; // skip "Preparing the game" (same as MACKY_PREPARE=0)
        } else if (std::strcmp(argv[i], "--no-native-module") == 0) {
            no_native_module = true;
        } else if (std::strcmp(argv[i], "--max-steps") == 0 && i + 1 < argc) {
            max_steps_override = std::strtoull(argv[++i], nullptr, 10);
        }
    }

    const std::string home = macky::game::HomeDir();
    bool dev_console_cfg = false;
    int fullscreen_cfg = -1; // pantalla_completa= of launch.cfg
    const std::string state_dir = macky::game::StateDir(home, "TheSims2");
    std::string cache_url = kDefaultSharedCacheUrl, semilla_url;
    bool user_quit = false; // the user closed the window: a normal exit for the shared cache

    if (no_native_module) native_module.clear();
    if (exe_override.empty() || native_module.empty()) {
        const macky::game::LaunchConfig cfg = macky::game::ReadLaunchConfig(state_dir + "/launch.cfg", home);
        // native_module= belongs to the exe of the same file: another copy (--exe, as the launcher's play does)
        // prepares its own. Without exe= in the file nothing says which exe it was built for, so --exe skips it.
        std::error_code cfg_ec;
        const bool cfg_exe = exe_override.empty() ||
                             (!cfg.exe.empty() && (exe_override == cfg.exe || fs::equivalent(exe_override, cfg.exe, cfg_ec)));
        if (exe_override.empty()) exe_override = cfg.exe;
        if (native_module.empty() && !no_native_module && cfg_exe) native_module = cfg.native_module;
        dev_console_cfg = cfg.dev_console;
        fullscreen_cfg = cfg.pantalla_completa;
        if (!cfg.cache_url.empty()) cache_url = cfg.cache_url;
        semilla_url = cfg.semilla_url;
        // coverage=1: record coverage without environment variables (the recorder reads MACKY_COVERAGE);
        // the folder is per exe, so it is set once the exe is known (below).
        coverage_cfg = cfg.coverage;
    }

    // Keep the last log lines in memory for Help > "Send performance data…" (still forwards them).
    macky::diag::StartLogCapture();

    macky::game::RaiseOpenFileLimit("[TheSims2]");

    // Saves live directly in ~/Documents/Games/The Sims 2 (Win32Vfs strips "EA Games/The Sims 2"),
    // pinned "Keep Downloaded" once per Mac; caches go to Application Support/MackyGames/The Sims 2.
    const macky::GameSavePaths paths = macky::ConfigureGameSaveRoot("The Sims 2", "EA Games/The Sims 2");
    const std::string& docs_dir = paths.game_docs_dir;
    const std::string& app_support_dir = paths.app_support_dir;
    std::error_code ec;

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::cerr << "[TheSims2] SDL_Init failed: " << SDL_GetError() << "\n";
        return 1;
    }
    SDL_DisableScreenSaver(); // keep the display awake while the game runs (re-enabled on exit)

    // Language of the app and of the game (one code for both): macOS language mapped to the game's languages,
    // the player's saved choice, or a one-time native picker. SDL_Init created NSApp, which the picker needs.
    std::string lang_code;
    {
        macky::locale::Options lo;
        lo.game_id = "TheSims2";
        lo.state_dir = state_dir;
        lo.supported = sims2::SupportedCodes();
        lang_code = macky::locale::Init(lo).code;
        macky::SetGuestLcid(sims2::RegistryFor(lang_code).lcid);
        std::cout << "[TheSims2] language: " << lang_code << " (lcid 0x" << std::hex << sims2::RegistryFor(lang_code).lcid << std::dec << ")\n";
    }

    // The window opens on the display under the mouse (else the primary one); its size follows that display.
    const int open_display = macky::present::DisplayForNewWindow();
    const macky::present::WindowSize win_size = macky::present::PickWindowSizeForDisplay(
        open_display, kMaxWindowWidth, {macky::kDefaultDesktopWidth, macky::kDefaultDesktopHeight});
    const uint32_t kWidth = win_size.w;
    const uint32_t kHeight = win_size.h;
    macky::SetHostPrimaryDisplaySize(kWidth, kHeight);
    std::cout << "[TheSims2] window and virtual desktop: " << kWidth << "x" << kHeight << " (display " << open_display << ")\n";
    SyncUserPropsDisplayMode(docs_dir + "/Config/userProps.xml", kWidth, kHeight);
    SDL_Window* window = SDL_CreateWindow(
        "The Sims 2", // only the game's name, always
        SDL_WINDOWPOS_CENTERED_DISPLAY(open_display),
        SDL_WINDOWPOS_CENTERED_DISPLAY(open_display),
        kWidth,
        kHeight,
        SDL_WINDOW_METAL | SDL_WINDOW_ALLOW_HIGHDPI | SDL_WINDOW_HIDDEN); // shown by HideUntilTakeOver

    if (!window) {
        std::cerr << "[TheSims2] SDL_CreateWindow failed: " << SDL_GetError() << "\n";
        SDL_Quit();
        return 1;
    }
    // Native full screen (green button, Ctrl+Cmd+F): its own Space, where macOS turns Game Mode on and presents
    // the game's layer straight to the display ("Direct" in the Metal HUD). The window keeps its shape on resize;
    // it already has the full-screen area's shape, so the image fills the screen (bars only on a display of
    // another shape). Starts there with pantalla_completa=1 / MACKY_PANTALLA_COMPLETA=1, or as it was at the
    // last normal exit. Not in test runs.
    macky::EnableNativeFullscreen(window);
    macky::HideUntilTakeOver(window);
    macky::boot_screen::ApplyBundleDockIcon();
    // Typed text arrives as SDL_TEXTINPUT (the character the macOS layout/dead keys/IME composed) and
    // becomes WM_CHAR in cp1252; without this SDL sends no text events at all.
    SDL_StartTextInput();

    // Retina: the back buffer and the loading-screen texture use the drawable's real pixels
    // (2x on Retina), while the game's virtual desktop and the mouse mapping stay in points.
    // SDL2 answers SDL_Metal_GetDrawableSize with the point size until a Metal view exists
    // (macky-core creates it inside CreateDevice), so take the larger of it and the window's
    // pixel size.
    int drawable_w = 0, drawable_h = 0, pixel_w = 0, pixel_h = 0;
    SDL_Metal_GetDrawableSize(window, &drawable_w, &drawable_h);
    SDL_GetWindowSizeInPixels(window, &pixel_w, &pixel_h);
    const uint32_t kPxWidth = static_cast<uint32_t>(std::max({drawable_w, pixel_w, static_cast<int>(kWidth)}));
    const uint32_t kPxHeight = static_cast<uint32_t>(std::max({drawable_h, pixel_h, static_cast<int>(kHeight)}));
    const float kPxScale = static_cast<float>(kPxWidth) / static_cast<float>(kWidth);
    std::cout << "[TheSims2] backbuffer Metal: " << kPxWidth << "x" << kPxHeight << " px (scale " << kPxScale << "x)\n";

    macky::SetPipelinePrepareProgress([](uint32_t, uint32_t) { SDL_PumpEvents(); }); // the app keeps answering while CreateDevice prepares pipelines
    macky::IDirect3D9* d3d = macky::Direct3DCreate9(macky::D3D_SDK_VERSION);
    macky::D3DPRESENT_PARAMETERS pp{};
    pp.BackBufferWidth = kPxWidth;
    pp.BackBufferHeight = kPxHeight;
    pp.Windowed = 1;
    pp.hDeviceWindow = window;

    macky::IDirect3DDevice9* device = nullptr;
    if (!d3d || d3d->CreateDevice(macky::D3DADAPTER_DEFAULT, macky::D3DDEVTYPE::HAL, window, 0, &pp, &device) != macky::D3D_OK) {
        if (d3d) d3d->Release();
        SDL_DestroyWindow(window);
        SDL_EnableScreenSaver();
        SDL_Quit();
        return 1;
    }
    {
        int w = 0, h = 0;
        SDL_Metal_GetDrawableSize(window, &w, &h);
        if (w > 0 && h > 0 && (static_cast<uint32_t>(w) != kPxWidth || static_cast<uint32_t>(h) != kPxHeight)) {
            std::cerr << "[TheSims2] warning: the Metal drawable is " << w << "x" << h << " px, the backbuffer "
                      << kPxWidth << "x" << kPxHeight << "\n";
        }
    }

    std::string game_root = DetectUserGameRoot(); // the Steam exe switches to its own copy below
    std::string exe_path;
    if (!exe_override.empty() && fs::exists(exe_override, ec)) {
        exe_path = exe_override;
    } else {
        for (const auto& c : DetectExeCandidates()) {
            if (fs::exists(c, ec)) {
                exe_path = c;
                break;
            }
        }
    }

    // Which copy this exe is (sims2/sources.hpp, by SHA-256): coverage map and native module are per exe, and
    // the Steam copy runs with its own data root and the Steam client bridge (sims2/steam_guest.hpp).
    std::string exe_sha256;
    bool steam_exe = false;
    bool dev_securom = false;
    if (!exe_path.empty()) {
        const auto info = macky::sources::InspectExe(exe_path);
        exe_sha256 = info.ok ? info.sha256 : std::string();
        const sims2::KnownExe* known = exe_sha256.empty() ? nullptr : sims2::FindKnownExe(exe_sha256);
        steam_exe = known && known->kind == sims2::SourceKind::Steam;
        dev_securom = known && known->kind == sims2::SourceKind::Disc;
    }

    // The game's own loading screen, from the copy that is about to run (.../<pack>/TSBin/Sims2EP9.exe).
    auto art = sims2::LoadBootArt(exe_path.empty() ? game_root : fs::path(exe_path).parent_path().parent_path().parent_path().string());
    if (!art) art = sims2::LoadBootArt(game_root);
    if (!art) std::cout << "[TheSims2] loading screen: no art in this copy, using our own drawing\n";
    auto boot_screen = std::make_unique<macky::BootScreenD3D9>(device, kPxWidth, kPxHeight, kPxScale, sims2::MakeBootStyle(std::move(art)));
    // One bar for the whole start (macky::progress).
    // The defaults were measured on an M4 Pro and only size the first launch; a stage already done shows full.
    const std::string loading_times = state_dir + "/loading.tsv";
    const bool launched_before = fs::exists(loading_times, ec);
    const uint32_t work_area_margin = steam_exe ? 0u : kWorkAreaMargin; // GameContentSize
    auto plan = std::make_unique<macky::progress::Plan>(steam_exe
        ? std::vector<macky::progress::StageDef>{{"shaders", 0.3}, {"native", 150.0}, {"steam", 5.0}, {"engine", 3.0}}
        : std::vector<macky::progress::StageDef>{{"shaders", 0.3}, {"native", 43.0}, {"engine", 8.0}}, loading_times);
    bool plan_known = !launched_before; // until we know what is already converted, a later launch does not claim that nothing is
    sims2::LoadingJokes jokes(state_dir + "/jokes.txt");
    const auto screen_start = std::chrono::steady_clock::now();
    const bool reduce_motion = macky::boot_screen::ReduceMotionEnabled();
    auto draw_ui = [&](macky::boot_screen::State st) {
        if (plan_known) macky::boot_screen::ApplySnapshot(plan->Take(), st);
        st.time_s = std::chrono::duration<double>(std::chrono::steady_clock::now() - screen_start).count();
        st.reduce_motion = reduce_motion;
        if (st.detail.empty()) st.detail = jokes.Text(st.time_s); // the second line, unless there is something to say
        boot_screen->Draw(st);
        macky::boot_screen::DescribeLoading(window, st);
    };

    // Step 1: Show initial screen immediately (Apple HIG loading-and-progress)
    macky::boot_screen::State ui_state;
    ui_state.status = macky::L("macky.loading.checking");
    draw_ui(ui_state);
    // The launcher's window becomes the game's: same place, then its own size or full screen.
    macky::TakeOverLauncherWindow(window);
    if (!smoke_test && !run_full_hybrid && macky::StartInNativeFullscreenIfWanted(window, state_dir, fullscreen_cfg)) {
        std::cout << "[TheSims2] starting in full screen\n";
    }

    if (!game_root.empty()) {
        macky::Win32Vfs::Instance().SetGameRoot(game_root);
    }
    const bool is_uc = !game_root.empty() && fs::exists(game_root + "/Fun with Pets/SP9", ec);
    macky::EnableHkcuPersistenceIn(state_dir); // the game's HKCU options survive; HKLM is seeded each run
    SeedSims2Registry(game_root, is_uc, sims2::RegistryFor(lang_code));

    macky::MEMORYSTATUS mem{};
    macky::GlobalMemoryStatus(&mem);

    macky::IDirectSound* dsound = nullptr;
    macky::DirectSoundCreate(nullptr, &dsound, nullptr);
    macky::DWORD speaker_cfg = 0;
    if (dsound) {
        dsound->GetSpeakerConfig(&speaker_cfg);
    }

    const std::string coverage_dir = state_dir + "/" + sims2::CoverageDirName(exe_sha256);
    if (coverage_cfg && !std::getenv("MACKY_COVERAGE")) ::setenv("MACKY_COVERAGE", coverage_dir.c_str(), 1);

    // Module for this exe, built locally from the bundle's coverage (macky-core prepare_screen.hpp).
    // An explicit --native-module / native_module= path wins and skips it.
    macky::prepare::ScreenParams screen_params;
    screen_params.game_id = "TheSims2";
    screen_params.log_tag = "[TheSims2]";
    screen_params.exe_path = exe_path;
    screen_params.state_dir = state_dir;
    screen_params.local_coverage_dir = coverage_dir;
    screen_params.module_path = state_dir + "/" + sims2::NativeModuleName(exe_sha256);
    if (steam_exe) {
        screen_params.image_snapshot = macky::DecryptedSnapshotPath(state_dir, exe_sha256);
    } else if (dev_securom) {
        screen_params.recomp_args = {"--lift-section", ".securom"}; // SecuROM's relocated functions in the rld-s2mg exe
    } else {
        screen_params.whole_program = true;
        screen_params.recomp_args = {"--static"};
    }
    screen_params.draw = draw_ui;
    screen_params.brief = true;
    const bool prepare_module = !exe_path.empty() && native_module.empty() && !no_native_module && !no_prepare;
    const bool build_module = prepare_module && macky::prepare::PrepareWillWait(screen_params);

    // What is already converted shows full from the start.
    const bool first_shaders = !fs::exists(macky::prep::D3D9MslDir(app_support_dir + "/shader_cache"), ec);
    if (!first_shaders) plan->Skip("shaders");
    if (!build_module) plan->Skip("native");
    plan_known = true;
    screen_params.plan = plan.get();

    // The exe's own data root, before anything is prepared from it.
    if (steam_exe) {
        // Its own copy's data: <root>/EP9/TSBin/Sims2EP9.exe -> <root>, Legacy layout.
        const std::string steam_root = fs::path(exe_path).parent_path().parent_path().parent_path().string();
        if (steam_root != game_root) {
            std::cout << "[TheSims2] Steam exe: data from its own copy " << steam_root << "\n";
            macky::Win32Vfs::Instance().SetGameRoot(steam_root);
            SeedSims2Registry(steam_root, false, sims2::RegistryFor(lang_code));
            game_root = steam_root;
        }
        // Never write HKCU\Software\Electronic Arts\The Sims 2 Ultimate Collection 25 (Steam's install script does):
        // with that key the exe keeps its saves in "The Sims 2 Legacy" and the player's own disappear from the game.
    }

    // Step 2: Prepare shaders with live status
    plan->Begin("shaders");
    ui_state.status = macky::L("macky.loading.graphics");
    draw_ui(ui_state);

    sims2::ShaderPrepStats shader_stats{};
    if (!game_root.empty()) {
        const std::string mat_pkg = macky::Win32Vfs::Instance().ResolvePath("Fun with Pets\\SP9\\TSData\\Res\\Materials\\Materials.package");
        const std::string alt_pkg = macky::Win32Vfs::Instance().ResolvePath("EP9\\TSData\\Res\\Materials\\Materials.package");
        const std::string pkg_to_use = fs::exists(mat_pkg, ec) ? mat_pkg : (fs::exists(alt_pkg, ec) ? alt_pkg : "");
        if (!pkg_to_use.empty()) {
            sims2::ShaderPreparer preparer;
            auto last_draw = std::chrono::steady_clock::now();
            preparer.PrepareFromPackage(
                pkg_to_use,
                app_support_dir + "/manifest.tsv",
                app_support_dir + "/shader_cache",
                shader_stats,
                [&](size_t done, size_t total, const sims2::ShaderPrepStats& st) {
                    const auto now = std::chrono::steady_clock::now();
                    if (done != total && now - last_draw < std::chrono::milliseconds(33)) return;
                    last_draw = now;
                    SDL_PumpEvents(); // keep macOS from flagging the window as unresponsive
                    // Reading scripts (Sims 2) first, with no number of its own; then macky::prep translates: its
                    // progress arrives only when the step is slow enough to deserve the screen (ScreenRule).
                    if (st.preparing) {
                        plan->Count(done, total);
                        ui_state.count = macky::L("macky.loading.graphics_n", {done, total});
                    }
                    draw_ui(ui_state);
                });
        }
    }

    // "Preparing the game": a first launch waits for its native module; later ones only check it here.
    if (prepare_module) {
        const macky::prepare::ScreenOutcome po = macky::prepare::RunPrepareScreen(screen_params);
        native_module = po.native_module;
        if (po.quit) {
            SDL_EnableScreenSaver();
            SDL_Quit();
            return 0;
        }
    }

    // Fallback when launched directly without the launcher: download Valve's signed Windows steamclient.dll
    // from Valve's public Linux Steam client CDN if neither the shared cache nor a local bottle has it.
    if (steam_exe && macky::steam_bridge::FindWindowsSteamClientDll().empty()) {
        ui_state.status = macky::L("macky.loading.steam_client");
        ui_state.count.clear();
        draw_ui(ui_state);
        macky::steam_bridge::FetchSteamClientOptions fopt;
        auto last_draw = std::chrono::steady_clock::now();
        bool quit_requested = false;
        fopt.progress = [&](uint64_t done, uint64_t total) {
            SDL_Event ev;
            while (SDL_PollEvent(&ev)) {
                if (ev.type == SDL_QUIT) quit_requested = true;
            }
            if (quit_requested) return false;
            const auto now = std::chrono::steady_clock::now();
            if (now - last_draw >= std::chrono::milliseconds(50)) {
                last_draw = now;
                if (total > 0) {
                    const uint64_t mb_done = done / (1024ull * 1024ull);
                    const uint64_t mb_total = std::max<uint64_t>(1, total / (1024ull * 1024ull));
                    ui_state.count = std::to_string(mb_done) + " / " + std::to_string(mb_total) + " MB";
                }
                draw_ui(ui_state);
            }
            return true;
        };
        const auto fres = macky::steam_bridge::FetchWindowsSteamClientDlls(fopt);
        if (fres.cancelled || quit_requested) {
            SDL_EnableScreenSaver();
            SDL_Quit();
            return 0;
        }
        if (fres.ok) {
            std::cout << "[TheSims2] Steam: downloaded Valve's steamclient.dll to " << fres.dll32_path << "\n";
        } else {
            std::cerr << "[TheSims2] Steam: could not download steamclient.dll (" << fres.error_code
                      << ": " << fres.detail << ")\n";
        }
    }

    std::string hybrid_summary = macky::L("sims2.hybrid.no_exe");
    bool ea_activation = false;     // stopped at EA's Activation.dll, which has no support yet: EA's servers were never reached
    std::string steam_error;        // what Steam's protection answered instead of unlocking the game
    bool hybrid_clean_exit = false; // the game quit by itself (ExitProcess from its own menu)
    if (!exe_path.empty()) {
        std::atomic<bool> hybrid_done{false};
        std::mutex frame_mutex;
        // Presentation (macky::present::DirectPresent): normal play presents the game's back buffer straight to
        // the window's CAMetalLayer on the GPU and the host draws only the loading screen; MACKY_PRESENT_CPU=1
        // or no layer: the frame is read back to the CPU by SetPresentFrameCallback and redrawn by the host.
        macky::present::DirectPresent presenter(window);
        const bool direct_present = presenter.Direct();
        std::cout << "[TheSims2] present: " << (direct_present ? "direct to the CAMetalLayer (GPU)" : "CPU copy (MACKY_PRESENT_CPU)") << "\n";
        // CPU path only.
        std::vector<uint32_t> live_pixels;
        uint32_t live_w = 0, live_h = 0;
        std::atomic<uint64_t> live_frame_seq{0};
        std::atomic<macky::X86HybridExecutor*> active_exec{nullptr};

        // Dev console, Help > "Send performance data…" and the opt-in shared cache (macky-core x86_game_host.hpp).
        {
            macky::game::ServicesOptions so;
            so.game_id = "sims2-mac";
            so.app_name = "The Sims 2";
            so.exe_path = exe_path;
            so.state_dir = state_dir;
            so.shader_cache_dir = app_support_dir + "/shader_cache";
            so.coverage_dir = coverage_dir;
            so.dev_console = dev_console_cfg;
            // The game paces Present at a fixed 60 Hz: budget against that, not the display refresh.
            so.frame_budget_ms = 1000.0 / 60.0;
            so.cache_url = cache_url;
            so.ask_consent = false; // the launcher asks, on a screen of its own
            so.semilla_url = semilla_url;
            so.seed_public_key_hex = kSeedPublicKeyHex;
            macky::game::InstallX86Services(so, &active_exec);
        }
        // Help > "Language…": reopen the picker (the choice applies on the next launch).
        macky::locale::InstallMenu();
        // Steam's protection works on the exe before the first instruction of the game: a stage of its own.
        bool steam_unlocking = steam_exe;
        plan->Begin(steam_exe ? "steam" : "engine");
        ui_state.status = macky::L(steam_exe ? "macky.loading.steam" : "macky.loading.starting");
        ui_state.count.clear();
        uint64_t files_before = macky::Win32Vfs::FilesOpened();
        // How far the stage is against its last launches: work done by the protection, then files the game has opened.
        auto follow_loading = [&] {
            const auto* ex = steam_unlocking ? active_exec.load(std::memory_order_acquire) : nullptr;
            if (ex) plan->CountLikeLastRun(ex->ProbeLive().steps / 1000000);
            if (ex && ex->DecryptedCodeReached()) {
                steam_unlocking = false;
                files_before = macky::Win32Vfs::FilesOpened();
                plan->Begin("engine");
                ui_state.status = macky::L("macky.loading.starting");
            }
            if (!steam_unlocking) plan->CountLikeLastRun(macky::Win32Vfs::FilesOpened() - files_before);
        };
        // Its message is said on our screen, not in a dialog over it.
        if (steam_exe) {
            macky::SetMessageBoxFilter([&](const std::string& text, const std::string& caption, uint32_t) {
                if (caption != "Steam Error") return 0;
                steam_error = text;
                return static_cast<int>(macky::kIdOk);
            });
        }
        // The game's first picture: from here on it has the window.
        auto finish_loading = [&] {
            if (plan->Take().finished) return;
            follow_loading();
            plan->Finish();
            macky::boot_screen::StopDescribingLoading(window);
            std::cout << "[TheSims2] loading:";
            for (const auto& v : plan->Take().stages) std::cout << " " << v.id << " " << v.elapsed_s << " s (" << v.done << "/" << v.total << ")";
            std::cout << " | files opened " << macky::Win32Vfs::FilesOpened() - files_before << std::endl;
        };

        std::thread worker([&]() {
            macky::PeImage pe;
            if (pe.LoadFromFile(exe_path)) {
                macky::X86HybridExecutor exec;
                active_exec.store(&exec, std::memory_order_release);
                // The old raw dump of a rewritten .text (code_cache/cache_0x<base>.bin) is not written for the
                // Steam copy: its decrypted code has one place on this Mac, the 0600 snapshot of steam_guest.hpp.
                if (!steam_exe) exec.SetCacheDirectory(app_support_dir + "/code_cache");
                // The Steam exe always runs over its own Legacy-layout copy (steam_api.dll sits next to it).
                exec.SetGuestModulePath(is_uc && !steam_exe ? "C:\\Fun with Pets\\SP9\\TSBin\\Sims2EP9.exe"
                                                            : "C:\\EP9\\TSBin\\Sims2EP9.exe");
                // Live play: the virtual clock follows real time (macky-core ClockPolicy::kWallSync).
                // With the deterministic clock the EA logo movie, its audio and the intro timers
                // (0x5afc9a, 0x5af72a via 0xeb90ab) ran at steps/1000 = 0.64-0.77x of real time
                // while the loader kept the virtual CPU busy. MACKY_CLOCK=det restores the
                // reproducible clock for debugging.
                exec.SetClockPolicy(macky::X86HybridExecutor::ClockPolicy::kWallSync);
                // Mac delete key: Backspace in text controls, Delete (sell the held object) elsewhere.
                // Cmd+A: "select all" in the game's text field (sims2::SelectAllFilter).
                exec.SetHostInputFilter([filter = sims2::DeleteKeyFilter{}, select_all = sims2::SelectAllFilter{}](
                                            macky::X86HybridExecutor& e, macky::X86HybridExecutor::HostWindowEvent& ev) mutable {
                    const sims2::ReadU32 read = [&e](uint32_t va, uint32_t& out) { return e.ReadGuestU32(va, out); };
                    select_all.Apply(read, ev.message, ev.wparam, ev.lparam);
                    filter.Apply(read, ev.message, ev.wparam, ev.lparam);
                });
                if (presenter.Attach(exec)) {
                    // Crop the engine's 10 px work-area margin (right and bottom, clear colour 0x404080, see
                    // GameContentSize / 0x696235) so the client area fills the window.
                    const GameContent gc = GameContentSize(kWidth, kHeight, kWidth, kHeight, work_area_margin);
                    exec.SetPresentSourceRect(0, 0, static_cast<int32_t>(gc.w), static_cast<int32_t>(gc.h));
                } else {
                    exec.SetPresentFrameCallback([&](uint32_t w, uint32_t h, const uint32_t* bgra) {
                        {
                            std::lock_guard<std::mutex> lock(frame_mutex);
                            live_w = w;
                            live_h = h;
                            live_pixels.assign(bgra, bgra + static_cast<size_t>(w) * h);
                        }
                        const uint64_t seq = live_frame_seq.fetch_add(1, std::memory_order_release) + 1;
                        if (skip_intro && (seq == 3 || seq == 12 || seq == 25)) {
                            exec.PostHostWindowEvent(0x0100u, 0x20u, 0x00390001u); // WM_KEYDOWN VK_SPACE
                            exec.PostHostWindowEvent(0x0101u, 0x20u, 0xC0390001u); // WM_KEYUP VK_SPACE
                        }
                    });
                }
                // 1.75 GB of guest address space (a Large Address Aware 32-bit process has 2+ GB);
                // it stays below the import trampolines (0x7F000000) and the TEB.
                if (exec.LoadPe(pe, 0x70000000u)) {
                    if (steam_exe) {
                        sims2::SteamGuestSetup sg;
                        sg.state_dir = state_dir;
                        sg.exe_sha256 = exe_sha256;
                        sg.language = lang_code;
                        const char* helper = std::getenv("MACKY_RECOMP"); // development: outside the bundle
                        const std::string contents = macky::prepare::BundleContentsDir();
                        sg.recomp_helper = helper && *helper ? helper : contents.empty() ? "" : contents + "/Helpers/macky_recomp";
                        std::cout << "[TheSims2] Steam: " << sims2::PrepareSteamGuest(exec, sg).note << "\n";
                    }
                    // Interactive play has no step limit: the app only closes when the game exits
                    // or the user quits. --smoke-test keeps a short run; --max-steps N wins over both.
                    const uint64_t step_budget = max_steps_override > 0 ? max_steps_override
                                                 : smoke_test           ? 500000ull
                                                                        : UINT64_MAX;
                    if (!native_module.empty()) {
                        std::string module_error;
                        if (exec.LoadLiftedModule(native_module, module_error)) {
                            std::cout << "[TheSims2] native module: " << exec.LiftedFunctionCount()
                                      << " ARM64 functions (" << native_module << ")\n";
                        } else {
                            std::cerr << "[TheSims2] native module not loaded, everything runs in the interpreter: " << module_error << "\n";
                        }
                    }
                    const auto run_start = std::chrono::steady_clock::now();
                    auto hres = exec.RunFromEntry(step_budget);
                    {
                        const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - run_start).count();
                        std::cout << "[TheSims2] " << macky::game::X86RunSummary(exec, hres, secs) << "\n";
                    }
                    if (hres.halted_cleanly) {
                        hybrid_clean_exit = true;
                        hybrid_summary = macky::L("sims2.hybrid.ok", {hres.steps_executed});
                    } else {
                        ea_activation = hres.error.find("Activation.dll") != std::string::npos;
                        hybrid_summary = macky::L(hres.decrypted_code_detected ? "sims2.hybrid.steps_decrypted" : "sims2.hybrid.steps",
                                                  {hres.steps_executed, hres.error});
                    }
                } else {
                    hybrid_summary = macky::L("sims2.hybrid.map_error");
                }
                active_exec.store(nullptr, std::memory_order_release);
            } else {
                hybrid_summary = macky::L("sims2.hybrid.header_error");
            }
            hybrid_done.store(true);
        });

        // Keyboard, text, focus and mouse -> WM_* (macky-core x86_game_host.hpp): Ctrl+click as right click,
        // trackpad scroll in WHEEL_DELTA units, clicks on the bars dropped, WM_ACTIVATEAPP, Caps/Num Lock.
        macky::game::X86HostInput input(macky::win32kbd::KeyboardProfile::Sims2Mac()); // Aspyr key messages + Cmd as Ctrl, Cmd+Shift+Z redo
        // Cmd+A (Cmd alone, as the guest's Ctrl): the game has no select all, so its A key goes away and the host
        // posts the steps that select the text (sims2::SelectAllSequence).
        input.key_filter = [&input](const SDL_Event& event, std::vector<macky::win32kbd::PostedMessage>& out) {
            const SDL_Keymod mods = SDL_GetModState();
            if (event.key.keysym.scancode != SDL_SCANCODE_A || !input.keyboard().profile().cmd_as_ctrl ||
                !(mods & KMOD_GUI) || (mods & (KMOD_SHIFT | KMOD_ALT | KMOD_CTRL)))
                return;
            out.erase(std::remove_if(out.begin(), out.end(), [](const auto& m) {
                          return (m.message == 0x0100u || m.message == 0x0101u) && m.wparam == 'A';
                      }), out.end());
            if (event.type == SDL_KEYDOWN && event.key.repeat == 0) {
                for (const auto& m : sims2::SelectAllSequence()) out.push_back({m.message, m.wparam, m.lparam});
            }
        };

        macky::IDirect3DTexture9* game_tex = nullptr;
        uint32_t game_tex_w = 0, game_tex_h = 0;
        uint64_t uploaded_seq = 0;
        // --skip-intro with direct presentation: Space after this many drawn Presents (the CPU path counts
        // frames read back every 33 ms, about every second Present at 60 Hz: 3, 12, 25 there are 6, 24, 50 here).
        constexpr uint64_t kSkipIntroAt[3] = {6, 24, 50};
        size_t next_skip = 0;
        const auto worker_start = std::chrono::steady_clock::now();
        macky::SdlCursorPresenter cursor("[TheSims2]");

        // MACKY_AUTOCLICK="<virtual s>:<x>,<y>[;...]" (dev/measurement only): a left click at game
        // coordinates once the guest's virtual clock passes each time, so a scene that needs clicks
        // (the barrio) can be measured unattended and repeatably. Off unless the variable is set.
        struct AutoClick { double t; uint32_t x, y; };
        std::vector<AutoClick> autoclicks;
        if (const char* ac = std::getenv("MACKY_AUTOCLICK")) {
            std::string spec(ac);
            size_t pos = 0;
            while (pos < spec.size()) {
                size_t end = spec.find(';', pos);
                if (end == std::string::npos) end = spec.size();
                double t = 0; unsigned x = 0, y = 0;
                if (std::sscanf(spec.substr(pos, end - pos).c_str(), "%lf:%u,%u", &t, &x, &y) == 3) autoclicks.push_back({t, x, y});
                pos = end + 1;
            }
        }
        size_t next_autoclick = 0;

        // Closing (red button, Cmd+Q, app menu "Salir": SDL reports all three as SDL_QUIT). The game decides, as on
        // Windows: every request posts WM_CLOSE (0x10) to its window, even when it is slow; its wndproc
        // (0x6973d0 -> 0x696350) raises CanvasCloseEvent and the game's own quit dialog answers; with no listener it
        // hides the window and quits by itself. The rest (native dialog when it stops reading messages, signals,
        // 15 s deadline) is macky-core's close_flow.hpp.
        macky::CloseFlow::Options cfo;
        cfo.game_title = "The Sims 2";
        cfo.log_tag = "[TheSims2]";
        macky::CloseFlow close_flow(cfo);

        // MACKY_GUION=<file>: in-game test script (macky/guion.hpp, docs/guion.md in macky-core). Off when unset.
        // The script's 'salir' (and any failure) stops the game the way SIGTERM does (flush HKCU, stop the
        // emulator, coverage written): a WM_CLOSE could open the game's own "quit?" dialog and wait forever.
        std::unique_ptr<macky::guion::Runner> guion = macky::guion::FromEnv(macky::game::X86GuionHooks(
            [&active_exec]() { return active_exec.load(std::memory_order_acquire); },
            [&close_flow]() { close_flow.ForceQuit("guion"); }));

        // Window point -> game client coordinates: the part of the frame the game's window covers.
        const macky::game::PointMapper map_point = [&](float mx, float my) {
            auto* ex = active_exec.load(std::memory_order_acquire);
            // Size of the game's back buffer: the last Present's (direct path) or the uploaded texture's.
            uint32_t fw = game_tex_w ? game_tex_w : 800u;
            uint32_t fh = game_tex_h ? game_tex_h : 600u;
            if (direct_present) {
                fw = presenter.FrameWidth() ? presenter.FrameWidth() : kWidth; // before the first Present the game's desktop is the window
                fh = presenter.FrameHeight() ? presenter.FrameHeight() : kHeight;
            }
            const GameContent gc = GameContentSize(fw, fh, kWidth, kHeight, work_area_margin);
            const uint32_t gw = gc.w;
            const uint32_t gh = gc.h;
            // SDL reports window points (kWidth x kHeight logical, not Retina pixels); map them through the
            // same viewport we draw.
            int win_w = 0, win_h = 0;
            SDL_GetWindowSize(window, &win_w, &win_h);
            // Direct path: the GPU stretches the presented part of the back buffer over the whole drawable, so
            // the viewport is the window. That part is the source rect set at attach (the client area, without
            // the engine's 10 px margin), not the whole back buffer: mapping by the back buffer put the hit
            // point up to 10 px below the pointer, worst at the bottom and right edges (the family name field
            // sat 10 pt above its picture). In native full screen the GPU keeps that part's proportions: the
            // viewport is the same rectangle (macky::present::ShownRect), the whole window when the shapes match
            // (the usual case: the window has the full-screen area's shape), with bars otherwise.
            const bool direct_live = direct_present && presenter.GameOnScreen();
            uint32_t shown_w = fw, shown_h = fh;
            bool full_screen = false;
            if (direct_live && ex) {
                int32_t src[4] = {};
                if (ex->PresentSourceRect(src) && src[0] == 0 && src[1] == 0 && src[2] > 0 && src[3] > 0) {
                    shown_w = std::min(fw, static_cast<uint32_t>(src[2]));
                    shown_h = std::min(fh, static_cast<uint32_t>(src[3]));
                }
                full_screen = macky::WindowInNativeFullscreen(window);
            }
            const macky::present::PointRect shown =
                macky::present::ShownRect(static_cast<float>(win_w), static_cast<float>(win_h), shown_w, shown_h, full_screen);
            const Viewport vp = direct_live ? Viewport{shown.x, shown.y, shown.w, shown.h}
                                            : GameViewport(static_cast<float>(win_w), static_cast<float>(win_h), gc, fw, fh);
            macky::game::GamePoint p;
            p.inside = mx >= vp.x && mx < vp.x + vp.w && my >= vp.y && my < vp.y + vp.h;
            p.x = static_cast<uint32_t>(std::clamp<int>(static_cast<int>((mx - vp.x) * gw / vp.w), 0, static_cast<int>(gw - 1)));
            p.y = static_cast<uint32_t>(std::clamp<int>(static_cast<int>((my - vp.y) * gh / vp.h), 0, static_cast<int>(gh - 1)));
            if (direct_live) {
                macky::present::MapWindowPointToGame(mx, my, static_cast<float>(win_w), static_cast<float>(win_h), shown_w, shown_h,
                                                     gw, gh, full_screen, p.x, p.y);
            }
            return p;
        };

        while (!hybrid_done.load()) {
            cursor.Update();
            if (guion) guion->Tick();
            close_flow.Tick(active_exec.load(std::memory_order_acquire), hybrid_done.load());
            if (next_autoclick < autoclicks.size()) {
                if (auto* ex = active_exec.load(std::memory_order_acquire)) {
                    const AutoClick& c = autoclicks[next_autoclick];
                    if (static_cast<double>(ex->PeekVirtualMicros()) / 1e6 >= c.t) {
                        macky::game::PostClick(*ex, c.x, c.y, 0);
                        std::fprintf(stderr, "[autoclick] t=%.3fs (%u,%u)\n", c.t, c.x, c.y);
                        ++next_autoclick;
                    }
                }
            }
            SDL_Event event{};
            // With the close dialog open its modal session reads the events: SDL must not take them.
            while (!close_flow.DialogOpen() && SDL_PollEvent(&event)) {
                auto* ex = active_exec.load(std::memory_order_acquire);
                if (event.type == SDL_QUIT) {
                    close_flow.OnQuitEvent(ex);
                    break;
                }
                if (ex) input.OnEvent(event, *ex, map_point);
            }

            if (direct_present) {
                if (auto* ex = active_exec.load(std::memory_order_acquire)) {
                    // From the first drawn frame the game owns the layer: the host never presents there again.
                    presenter.Update(ex);
                    if (presenter.GameOnScreen()) finish_loading();
                    if (skip_intro && next_skip < 3 && presenter.DrawnPresents() >= kSkipIntroAt[next_skip]) {
                        ex->PostHostWindowEvent(0x0100u, 0x20u, 0x00390001u); // WM_KEYDOWN VK_SPACE
                        ex->PostHostWindowEvent(0x0101u, 0x20u, 0xC0390001u); // WM_KEYUP VK_SPACE
                        ++next_skip;
                    }
                }
            }
            const uint64_t seq = live_frame_seq.load(std::memory_order_acquire);
            if (!direct_present && seq != uploaded_seq) {
                std::lock_guard<std::mutex> lock(frame_mutex);
                if (live_w > 0 && live_h > 0 && live_pixels.size() == static_cast<size_t>(live_w) * live_h) {
                    if (!game_tex || game_tex_w != live_w || game_tex_h != live_h) {
                        if (game_tex) game_tex->Release();
                        game_tex = nullptr;
                        device->CreateTexture(live_w, live_h, 1, 0, macky::D3DFMT_A8R8G8B8, 0, &game_tex, nullptr);
                        game_tex_w = live_w;
                        game_tex_h = live_h;
                    }
                    if (game_tex) {
                        macky::D3DLOCKED_RECT lr{};
                        if (game_tex->LockRect(0, &lr, nullptr, 0) == macky::D3D_OK) {
                            const size_t row_bytes = static_cast<size_t>(live_w) * 4u;
                            for (uint32_t y = 0; y < live_h; ++y) {
                                std::memcpy(static_cast<uint8_t*>(lr.pBits) + static_cast<size_t>(y) * lr.Pitch,
                                            live_pixels.data() + static_cast<size_t>(y) * live_w,
                                            row_bytes);
                            }
                            game_tex->UnlockRect(0);
                        }
                    }
                    uploaded_seq = seq;
                }
            }

            if (direct_present && presenter.GameOnScreen()) {
                // Nothing to draw: the game presents on its own thread.
            } else if (game_tex) {
                finish_loading();
                // Back buffer is kPxWidth x kPxHeight pixels; keep the aspect ratio of the game's
                // client area inside it and show only that area of the frame.
                const GameContent gc = GameContentSize(game_tex_w, game_tex_h, kWidth, kHeight, work_area_margin);
                const Viewport vp = GameViewport(static_cast<float>(kPxWidth), static_cast<float>(kPxHeight), gc,
                                                 game_tex_w, game_tex_h);
                macky::PresentTexturedQuad(device, game_tex, vp.w / kPxWidth, vp.h / kPxHeight,
                                    static_cast<float>(gc.w) / game_tex_w, static_cast<float>(gc.h) / game_tex_h);
            } else {
                // Until the first Present.
                const float t = std::chrono::duration<float>(std::chrono::steady_clock::now() - worker_start).count();
                ui_state.pulse = 0.5f + 0.5f * std::sin(t * 3.9f);
                follow_loading();
                draw_ui(ui_state);
            }
            SDL_Delay(16);
        }
        close_flow.CloseDialog(); // the game ended while the question was open: nothing left to ask
        user_quit = close_flow.UserQuit();
        worker.join();
        macky::SetMessageBoxFilter({});
        cursor.Reset();
        if (game_tex) game_tex->Release();
    }

    // Step 4: Ready state
    const uint32_t ram_mb = static_cast<uint32_t>(mem.dwTotalPhys / (1024 * 1024));
    const uint32_t vram_mb = device->GetAvailableTextureMem() / (1024 * 1024);
    ui_state.status = macky::L("sims2.boot.ready", {shader_stats.translated_ok, hybrid_summary});
    const std::string audio_layout = speaker_cfg == macky::DSSPEAKER_7POINT1 ? "7.1" : (speaker_cfg == macky::DSSPEAKER_5POINT1 ? "5.1" : macky::L("sims2.audio.stereo"));
    ui_state.detail = macky::L("sims2.boot.ready_detail", {ram_mb, vram_mb, audio_layout});
    if (ea_activation) { // said to the player; the technical line stays in the log
        ui_state.status = macky::L("sims2.boot.ea_activation");
        ui_state.detail = macky::L("sims2.boot.ea_activation_detail");
    }
    if (!steam_error.empty()) {
        hybrid_clean_exit = false; // the protection quits after its message: the screen stays to say it
        const std::string code = sims2::SteamErrorCode(steam_error);
        const bool account = sims2::SteamAccountLacksGame(code);
        ui_state.status = macky::L(account ? "sims2.boot.steam_account" : "sims2.boot.steam_refused");
        ui_state.detail = account ? macky::L("sims2.boot.steam_account_detail") : macky::L("sims2.boot.steam_refused_detail", {code});
    }
    if (ea_activation || !steam_error.empty()) plan->Fail(); // the stage stops moving: nothing is running any more
    plan->Cancel(); // the game never got to its first picture: the bar stays where it was
    ui_state.pulse = 0.0f;
    draw_ui(ui_state);

    std::cout << "[TheSims2.app] RAM=" << ram_mb << "MB | VRAM=" << vram_mb << "MB"
              << " | SpeakerCfg=" << speaker_cfg
              << " | ShadersTranslated=" << shader_stats.translated_ok
              << " | " << hybrid_summary
              << " | Saves=" << docs_dir << "\n";

    // The status screen stays only to show an error. Quitting from the game's menu closes the app,
    // as on Windows, and so does a --max-steps measurement run.
    bool running = !(hybrid_clean_exit || max_steps_override > 0 || user_quit);
    int frames = 0;
    while (running) {
        if (macky::TerminationRequested()) { // SIGTERM/SIGINT: flush and close
            running = false;
            user_quit = true;
            macky::Win32Registry::Instance().FlushHkcu();
        }
        SDL_Event event{};
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT ||
                (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE)) {
                running = false;
                macky::Win32Registry::Instance().FlushHkcu();
                if (event.type == SDL_QUIT) user_quit = true;
            }
        }
        draw_ui(ui_state);
        ++frames;
        if ((smoke_test || run_full_hybrid) && frames >= 3) {
            running = false;
        }
    }

    boot_screen.reset(); // its texture goes before the device
    if (dsound) dsound->Release();
    device->Release();
    d3d->Release();
    if (!smoke_test && !run_full_hybrid) macky::RememberFullscreen(window, state_dir); // next start: same state
    macky::ReturnToLauncherWindow(window);
    SDL_DestroyWindow(window);
    SDL_EnableScreenSaver();
    SDL_Quit();
    macky::Win32Registry::Instance().FlushHkcu();
    if (hybrid_clean_exit || user_quit) macky::shared_cache::MarkCleanExit(); // the exit hook uploads after the coverage map is written
    return 0;
}
