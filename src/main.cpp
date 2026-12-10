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
#include "sims2/prepare_screen.hpp"
#include "sims2/steam_guest.hpp"
#include "macky/image_snapshot.hpp"
#include "macky/game_sources.hpp"
#include "sims2/shader_prep.hpp"
#include "sims2/sources.hpp"
#include "macky/boot_screen.hpp"
#include "sims2/boot_style.hpp"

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

// shared-cache Worker (Cloudflare account "mackygames"). Override with cache_url= in launch.cfg.
// Off for now (Esteban, 2026-12-02): data is imported by hand until the repos move to GitHub. To turn it on
// again: "https://macky-cache.mackygames.workers.dev" here, or cache_url= in launch.cfg.
constexpr const char* kDefaultSharedCacheUrl = "";
// Ed25519 public key (64 hex) that signs the seed packages (macky_semilla clave-publica).
constexpr const char* kSeedPublicKeyHex = "82898c3481bd460fc1abd2ff06d8f6a2bd39dc8e52eac821bff8788dd03ea859";

struct FullscreenVertex {
    float x, y, z;
    macky::D3DCOLOR color;
    float u, v;
};

std::string GetHomeDir() {
    const char* home = std::getenv("HOME");
    return home ? std::string(home) : "/tmp";
}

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

// Optional per-user launch settings, so a double-clicked TheSims2.app finds the user's own
// executable and ARM64 module without any path in the repo:
//   ~/Library/Application Support/MackyGames/TheSims2/launch.cfg
//   exe=/path/to/Sims2EP9.exe
//   native_module=/path/to/Sims2EP9.dylib
//   dev_console=1   (development: View > Consola de desarrollo; same as MACKY_DEV_CONSOLE=1)
//   coverage=1      (record code coverage without MACKY_COVERAGE; test copies ship with it on)
//   cache_url= (base URL of the shared-cache Worker; empty = sharing off, see macky-core/infra/cache-worker)
//   semilla_url=    (base URL of the signed seed package; default: <cache_url>/v1/seed/<game>/<exe sha256>/)
//   pantalla_completa=1  (start in native full screen; 0 = in a window. Unset: as the game was at its last
//                    normal exit. MACKY_PANTALLA_COMPLETA=1|0 wins over both; see macky-core docs/modo-juego.md)
// Empty lines and lines starting with '#' are ignored; a leading "~/" expands to $HOME.
struct LaunchConfig {
    std::string exe;
    std::string native_module;
    bool dev_console = false; // dev_console=1: View > Consola de desarrollo (also MACKY_DEV_CONSOLE=1)
    bool coverage = false;    // coverage=1: same as MACKY_COVERAGE=<default coverage folder>
    std::string cache_url; // cache_url=: Worker base URL
    std::string semilla_url;    // semilla_url=: seed package base URL (ends with '/')
    int pantalla_completa = -1; // pantalla_completa=1|0: start in native full screen or in a window (-1 unset)
};

std::string Trim(const std::string& s) {
    const size_t b = s.find_first_not_of(" \t\r");
    if (b == std::string::npos) return {};
    return s.substr(b, s.find_last_not_of(" \t\r") - b + 1);
}

LaunchConfig ReadLaunchConfig(const std::string& path, const std::string& home) {
    LaunchConfig cfg;
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        line = Trim(line);
        if (line.empty() || line[0] == '#') continue;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = Trim(line.substr(0, eq));
        std::string value = Trim(line.substr(eq + 1));
        if (value.rfind("~/", 0) == 0) value = home + value.substr(1);
        if (key == "exe") cfg.exe = value;
        else if (key == "native_module") cfg.native_module = value;
        else if (key == "dev_console") cfg.dev_console = macky::devconsole::ParseFlag(value);
        else if (key == "coverage") cfg.coverage = macky::devconsole::ParseFlag(value);
        else if (key == "cache_url") cfg.cache_url = value;
        else if (key == "semilla_url") cfg.semilla_url = value;
        else if (key == "pantalla_completa") cfg.pantalla_completa = macky::ParseOnOff(value);
    }
    return cfg;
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
bool WriteFileAtomic(const std::string& path, const std::string& data) {
    const std::string tmp = path + ".tmp";
    const int fd = ::open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return false;
    size_t off = 0;
    while (off < data.size()) {
        const ssize_t n = ::write(fd, data.data() + off, data.size() - off);
        if (n < 0) {
            if (errno == EINTR) continue;
            ::close(fd);
            ::unlink(tmp.c_str());
            return false;
        }
        off += static_cast<size_t>(n);
    }
    if (::fsync(fd) != 0 || ::close(fd) != 0) {
        ::unlink(tmp.c_str());
        return false;
    }
    std::error_code ec;
    fs::copy_file(path, path + ".bak", fs::copy_options::overwrite_existing, ec);
    if (ec || std::rename(tmp.c_str(), path.c_str()) != 0) {
        ::unlink(tmp.c_str());
        return false;
    }
    return true;
}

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
        std::cerr << "[TheSims2] userProps.xml: activeDeviceDisplayMode ilegible (\"" << value << "\"), no se toca\n";
        return;
    }
    if (saved_w == width && saved_h == height) return;
    std::string suffix = value.substr(static_cast<size_t>(consumed)); // "x32x60": depth and refresh stay
    if (suffix.empty()) suffix = "x32x60";
    const std::string updated = text.substr(0, value_begin + 1) + std::to_string(width) + "x" + std::to_string(height) +
                                suffix + text.substr(value_end);
    if (!WriteFileAtomic(path, updated)) {
        std::cerr << "[TheSims2] userProps.xml: no se pudo actualizar activeDeviceDisplayMode: " << std::strerror(errno) << "\n";
        return;
    }
    std::cout << "[TheSims2] monitor cambiado: activeDeviceDisplayMode " << saved_w << "x" << saved_h << " -> "
              << width << "x" << height << "\n";
}

// Guest cursor (USER32 SetCursor/ShowCursor, published by macky-core) -> native macOS cursor.
// Main thread only: SDL/AppKit cursors must not be touched from the emulation thread.
class HostCursorPresenter {
public:
    ~HostCursorPresenter() { Reset(); }

    void Update() {
        const uint64_t seq = macky::HostCursorSeq();
        if (seq != seen_seq_) {
            seen_seq_ = seq;
            Apply(macky::GetHostCursor());
        } else if (frames_.size() > 1) {
            Animate();
        }
    }

    // Back to the macOS arrow (the game ended, or the app is closing).
    void Reset() {
        if (!frames_.empty() || system_) SDL_SetCursor(SDL_GetDefaultCursor());
        Free();
        SDL_ShowCursor(SDL_ENABLE);
    }

private:
    static SDL_Cursor* MakeColorCursor(const macky::HostCursorImage& img) {
        if (img.width == 0 || img.height == 0 || img.rgba.size() != static_cast<size_t>(img.width) * img.height * 4u)
            return nullptr;
        SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormatFrom(
            const_cast<uint8_t*>(img.rgba.data()), static_cast<int>(img.width), static_cast<int>(img.height), 32,
            static_cast<int>(img.width * 4u), SDL_PIXELFORMAT_RGBA32);
        if (!surf) return nullptr;
        SDL_Cursor* c = SDL_CreateColorCursor(surf, static_cast<int>(img.hot_x), static_cast<int>(img.hot_y));
        SDL_FreeSurface(surf);
        if (!c) std::cerr << "[TheSims2] SDL_CreateColorCursor fallo: " << SDL_GetError() << "\n";
        return c;
    }

    static SDL_SystemCursor SdlSystemCursor(macky::SystemCursorKind k) {
        using K = macky::SystemCursorKind;
        switch (k) {
            case K::IBeam: return SDL_SYSTEM_CURSOR_IBEAM;
            case K::Wait: return SDL_SYSTEM_CURSOR_WAIT;
            case K::Crosshair: return SDL_SYSTEM_CURSOR_CROSSHAIR;
            case K::WaitArrow: return SDL_SYSTEM_CURSOR_WAITARROW;
            case K::SizeNWSE: return SDL_SYSTEM_CURSOR_SIZENWSE;
            case K::SizeNESW: return SDL_SYSTEM_CURSOR_SIZENESW;
            case K::SizeWE: return SDL_SYSTEM_CURSOR_SIZEWE;
            case K::SizeNS: return SDL_SYSTEM_CURSOR_SIZENS;
            case K::SizeAll: return SDL_SYSTEM_CURSOR_SIZEALL;
            case K::No: return SDL_SYSTEM_CURSOR_NO;
            case K::Hand: return SDL_SYSTEM_CURSOR_HAND;
            default: return SDL_SYSTEM_CURSOR_ARROW;
        }
    }

    void Free() {
        for (SDL_Cursor* c : frames_) SDL_FreeCursor(c);
        frames_.clear();
        ms_.clear();
        if (system_) SDL_FreeCursor(system_);
        system_ = nullptr;
    }

    void Apply(const macky::HostCursorState& st) {
        std::vector<SDL_Cursor*> frames;
        std::vector<uint32_t> ms;
        SDL_Cursor* system = nullptr;
        if (st.custom) {
            if (st.steps.size() > 1) { // animated .ani: one native cursor per step
                for (const auto& step : st.steps) {
                    if (SDL_Cursor* c = MakeColorCursor(step.image)) { frames.push_back(c); ms.push_back(step.ms); }
                }
            } else if (SDL_Cursor* c = MakeColorCursor(st.image)) {
                frames.push_back(c);
                ms.push_back(0);
            }
        } else {
            system = SDL_CreateSystemCursor(SdlSystemCursor(macky::SystemCursorKindFor(st.system_id)));
        }
        SDL_Cursor* shown = !frames.empty() ? frames[0] : (system ? system : SDL_GetDefaultCursor());
        SDL_SetCursor(shown);
        Free(); // after SDL_SetCursor: the old native cursor is no longer the active one
        frames_ = std::move(frames);
        ms_ = std::move(ms);
        system_ = system;
        idx_ = 0;
        next_tick_ = SDL_GetTicks64() + (ms_.empty() ? 0u : ms_[0]);
        SDL_ShowCursor(st.visible ? SDL_ENABLE : SDL_DISABLE);
    }

    void Animate() {
        const uint64_t now = SDL_GetTicks64();
        if (now < next_tick_) return;
        idx_ = (idx_ + 1) % frames_.size();
        SDL_SetCursor(frames_[idx_]);
        // Do not accumulate delay after a stall: schedule from now.
        next_tick_ = now + std::max<uint32_t>(1u, ms_[idx_]);
    }

    std::vector<SDL_Cursor*> frames_; // custom cursor (1 frame) or animation steps
    std::vector<uint32_t> ms_;
    SDL_Cursor* system_ = nullptr;
    size_t idx_ = 0;
    uint64_t next_tick_ = 0;
    uint64_t seen_seq_ = 0;
};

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
struct GameContent {
    uint32_t w, h;
};

GameContent GameContentSize(uint32_t frame_w, uint32_t frame_h, uint32_t desktop_w, uint32_t desktop_h) {
    constexpr uint32_t kWorkAreaMargin = 10u;
    const auto client = [](uint32_t frame, uint32_t desktop) {
        return (frame >= desktop && desktop > kWorkAreaMargin) ? std::min(frame, desktop - kWorkAreaMargin) : frame;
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

// Clears to black and draws `tex` on a centered quad covering `half_w` x `half_h` in NDC, sampling
// the texture from (0, 0) to (`u_max`, `v_max`).
void PresentTexturedQuad(macky::IDirect3DDevice9* device, macky::IDirect3DTexture9* tex, float half_w, float half_h,
                         float u_max = 1.0f, float v_max = 1.0f) {
    const macky::D3DCOLOR white = macky::D3DCOLOR_XRGB(255, 255, 255);
    const FullscreenVertex quad[6] = {
        {-half_w,  half_h, 0.0f, white, 0.0f,  0.0f},
        { half_w,  half_h, 0.0f, white, u_max, 0.0f},
        { half_w, -half_h, 0.0f, white, u_max, v_max},
        {-half_w,  half_h, 0.0f, white, 0.0f,  0.0f},
        { half_w, -half_h, 0.0f, white, u_max, v_max},
        {-half_w, -half_h, 0.0f, white, 0.0f,  v_max},
    };
    device->Clear(0, nullptr, macky::D3DCLEAR_TARGET, macky::D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0);
    device->BeginScene();
    device->SetTexture(0, tex);
    device->SetFVF(macky::D3DFVF_XYZ | macky::D3DFVF_DIFFUSE | macky::D3DFVF_TEX1);
    device->DrawPrimitiveUP(macky::D3DPRIMITIVETYPE::TRIANGLELIST, 2, quad, sizeof(FullscreenVertex));
    device->EndScene();
    device->Present(nullptr, nullptr, nullptr, nullptr);
}

void DrawUiFrame(
    macky::IDirect3DDevice9* device,
    macky::IDirect3DTexture9* ui_tex,
    uint32_t width,
    uint32_t height,
    float scale,
    const macky::boot_screen::State& state) {
    // The screen is drawn on the CPU (tens of MB at Retina size): redraw only when the text or
    // progress changes, and let the pulse animate at most ~20 times per second.
    static macky::IDirect3DTexture9* last_tex = nullptr;
    static macky::boot_screen::State last;
    static const macky::boot_screen::Style style = sims2::MakeBootStyle();
    static auto last_render = std::chrono::steady_clock::time_point{};
    const auto now = std::chrono::steady_clock::now();
    const bool text_changed = ui_tex != last_tex || state.status != last.status || state.detail != last.detail;
    const bool motion_due = (state.progress != last.progress || std::fabs(state.pulse - last.pulse) > 0.02f) &&
                            now - last_render >= std::chrono::milliseconds(50);
    if (ui_tex && (text_changed || motion_due)) {
        macky::D3DLOCKED_RECT lr{};
        if (ui_tex->LockRect(0, &lr, nullptr, 0) == macky::D3D_OK) {
            macky::boot_screen::Render(style, state, width, height, lr.pBits, static_cast<uint32_t>(lr.Pitch), scale);
            ui_tex->UnlockRect(0);
            last_tex = ui_tex;
            last = state;
            last_render = now;
        }
    }
    PresentTexturedQuad(device, ui_tex, 1.0f, 1.0f);
}

// macOS starts processes with a soft limit of 256 descriptors; the engine opens hundreds of
// .package files across the EPs/SPs plus Downloads, and CreateFileA would fail silently.
// The kernel refuses rlim_cur above OPEN_MAX (10240) even when rlim_max is RLIM_INFINITY.
void RaiseOpenFileLimit() {
    rlimit rl{};
    if (getrlimit(RLIMIT_NOFILE, &rl) != 0) {
        std::cerr << "[TheSims2] getrlimit(RLIMIT_NOFILE) fallo: " << std::strerror(errno) << "\n";
        return;
    }
    const rlim_t before = rl.rlim_cur;
    const rlim_t target = std::min<rlim_t>(rl.rlim_max, 10240);
    if (target <= before) {
        std::cout << "[TheSims2] descriptores de archivo: " << before << " (sin cambios)\n";
        return;
    }
    rl.rlim_cur = target;
    if (setrlimit(RLIMIT_NOFILE, &rl) != 0) {
        rl.rlim_cur = std::min<rlim_t>(rl.rlim_max, OPEN_MAX);
        if (rl.rlim_cur <= before || setrlimit(RLIMIT_NOFILE, &rl) != 0) {
            std::cerr << "[TheSims2] no se pudo subir RLIMIT_NOFILE desde " << before << ": " << std::strerror(errno) << "\n";
            return;
        }
    }
    std::cout << "[TheSims2] descriptores de archivo: " << before << " -> " << rl.rlim_cur << "\n";
}

// Win32 MK_* flags for the buttons SDL reports as held (wParam of WM_MOUSEMOVE and friends).
uint32_t MouseKeyFlags(uint32_t sdl_buttons, bool left_is_right) {
    uint32_t mk = 0;
    if (sdl_buttons & SDL_BUTTON_LMASK) mk |= left_is_right ? 0x0002u : 0x0001u; // MK_LBUTTON / MK_RBUTTON
    if (sdl_buttons & SDL_BUTTON_RMASK) mk |= 0x0002u;                           // MK_RBUTTON
    if (sdl_buttons & SDL_BUTTON_MMASK) mk |= 0x0010u;                           // MK_MBUTTON
    const SDL_Keymod mod = SDL_GetModState();
    if (mod & KMOD_SHIFT) mk |= 0x0004u; // MK_SHIFT
    if ((mod & KMOD_CTRL) && !left_is_right) mk |= 0x0008u; // MK_CONTROL (not while Ctrl stands in for the right button)
    return mk;
}

void RegSetSz(macky::HKEY hk, const char* name, const std::string& value) {
    macky::RegSetValueExA(
        hk,
        name,
        0,
        macky::REG_SZ,
        reinterpret_cast<const macky::BYTE*>(value.c_str()),
        static_cast<macky::DWORD>(value.size() + 1));
}

void RegSetDword(macky::HKEY hk, const char* name, macky::DWORD value) {
    macky::RegSetValueExA(
        hk,
        name,
        0,
        macky::REG_DWORD,
        reinterpret_cast<const macky::BYTE*>(&value),
        sizeof(value));
}

// The game keeps user options in HKCU\Software\EA Games\The Sims 2; without persistence they
// reset every launch. HKLM stays seeded each run (SeedSims2Registry); only HKCU is saved.
void EnableSims2HkcuPersistence(const std::string& home) {
    macky::Win32Registry::Instance().EnableHkcuPersistence(
        home + "/Library/Application Support/MackyGames/TheSims2/registry_hkcu.json");
    // Guest writes are written through already; this covers any exit path that runs atexit.
    std::atexit([] { macky::Win32Registry::Instance().FlushHkcu(); });
}

void SeedSims2Registry(const std::string& game_root, bool is_uc, const sims2::RegistryLanguage& lang) {
    // Absent on a real install too: 0xeff200 only opens it to read StagingDir (AGENTS.md, Hallazgos,
    // "Registro Region y The Sims 2 SE"). Declared so the dev console does not list it as pending.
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

    const std::string home = GetHomeDir();
    bool dev_console_cfg = false;
    int fullscreen_cfg = -1; // pantalla_completa= of launch.cfg
    const std::string state_dir = home + "/Library/Application Support/MackyGames/TheSims2";
    std::string cache_url = kDefaultSharedCacheUrl, semilla_url;
    bool user_quit = false; // the user closed the window: a normal exit for the shared cache

    if (no_native_module) native_module.clear();
    if (exe_override.empty() || native_module.empty()) {
        const LaunchConfig cfg = ReadLaunchConfig(home + "/Library/Application Support/MackyGames/TheSims2/launch.cfg", home);
        if (exe_override.empty()) exe_override = cfg.exe;
        if (native_module.empty() && !no_native_module) native_module = cfg.native_module;
        dev_console_cfg = cfg.dev_console;
        fullscreen_cfg = cfg.pantalla_completa;
        if (!cfg.cache_url.empty()) cache_url = cfg.cache_url;
        semilla_url = cfg.semilla_url;
        // coverage=1: record coverage without environment variables (the recorder reads MACKY_COVERAGE);
        // the folder is per exe, so it is set once the exe is known (below).
        coverage_cfg = cfg.coverage;
    }

    // Keep the last log lines in memory for Help > "Enviar datos de rendimiento..." (still forwards them).
    macky::diag::StartLogCapture();

    RaiseOpenFileLimit();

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
        std::cout << "[TheSims2] idioma: " << lang_code << " (lcid 0x" << std::hex << sims2::RegistryFor(lang_code).lcid << std::dec << ")\n";
    }

    // The window opens on the display under the mouse (else the primary one); its size follows that display.
    const int open_display = macky::present::DisplayForNewWindow();
    const macky::present::WindowSize win_size = macky::present::PickWindowSizeForDisplay(
        open_display, kMaxWindowWidth, {macky::kDefaultDesktopWidth, macky::kDefaultDesktopHeight});
    const uint32_t kWidth = win_size.w;
    const uint32_t kHeight = win_size.h;
    macky::SetHostPrimaryDisplaySize(kWidth, kHeight);
    std::cout << "[TheSims2] ventana y escritorio virtual: " << kWidth << "x" << kHeight << " (pantalla " << open_display << ")\n";
    SyncUserPropsDisplayMode(docs_dir + "/Config/userProps.xml", kWidth, kHeight);
    SDL_Window* window = SDL_CreateWindow(
        "The Sims 2 — MackyGames (Apple Silicon Metal)",
        SDL_WINDOWPOS_CENTERED_DISPLAY(open_display),
        SDL_WINDOWPOS_CENTERED_DISPLAY(open_display),
        kWidth,
        kHeight,
        SDL_WINDOW_METAL | SDL_WINDOW_ALLOW_HIGHDPI);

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
    if (!smoke_test && !run_full_hybrid && macky::StartInNativeFullscreenIfWanted(window, state_dir, fullscreen_cfg)) {
        std::cout << "[TheSims2] arranca en pantalla completa\n";
    }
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
    std::cout << "[TheSims2] backbuffer Metal: " << kPxWidth << "x" << kPxHeight << " px (escala " << kPxScale << "x)\n";

    sims2::InstallPipelineProgressTitle(window); // pipelines n/N in the title while CreateDevice prepares them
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
            std::cerr << "[TheSims2] aviso: el drawable Metal mide " << w << "x" << h << " px, el backbuffer "
                      << kPxWidth << "x" << kPxHeight << "\n";
        }
    }

    macky::IDirect3DTexture9* ui_tex = nullptr;
    device->CreateTexture(kPxWidth, kPxHeight, 1, 0, macky::D3DFMT_A8R8G8B8, 0, &ui_tex, nullptr);

    // Step 1: Show initial screen immediately (Apple HIG loading-and-progress)
    macky::boot_screen::State ui_state;
    ui_state.status = macky::L("sims2.boot.verifying");
    ui_state.detail = macky::L("sims2.boot.saves", {docs_dir});
    ui_state.progress = 0.04f;
    DrawUiFrame(device, ui_tex, kPxWidth, kPxHeight, kPxScale, ui_state);

    const std::string game_root = DetectUserGameRoot();
    if (!game_root.empty()) {
        macky::Win32Vfs::Instance().SetGameRoot(game_root);
    }
    const bool is_uc = !game_root.empty() && fs::exists(game_root + "/Fun with Pets/SP9", ec);
    EnableSims2HkcuPersistence(home);
    SeedSims2Registry(game_root, is_uc, sims2::RegistryFor(lang_code));

    ui_state.status = macky::L("sims2.boot.finding_game");
    ui_state.detail = game_root.empty() ? macky::L("sims2.boot.no_game_folder") : game_root;
    ui_state.progress = 0.12f;
    DrawUiFrame(device, ui_tex, kPxWidth, kPxHeight, kPxScale, ui_state);

    macky::MEMORYSTATUS mem{};
    macky::GlobalMemoryStatus(&mem);

    macky::IDirectSound* dsound = nullptr;
    macky::DirectSoundCreate(nullptr, &dsound, nullptr);
    macky::DWORD speaker_cfg = 0;
    if (dsound) {
        dsound->GetSpeakerConfig(&speaker_cfg);
    }

    // Step 2: Prepare shaders with live status
    ui_state.status = macky::L("sims2.boot.shaders");
    ui_state.progress = 0.20f;
    DrawUiFrame(device, ui_tex, kPxWidth, kPxHeight, kPxScale, ui_state);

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
                    // Reading scripts (Sims 2) first, then macky::prep translates: its progress arrives only
                    // when the step is slow enough to deserve the screen (macky::prep::ScreenRule).
                    if (st.preparing) {
                        ui_state.status = macky::L("sims2.boot.shaders_n", {done});
                        ui_state.progress = 0.27f + 0.28f * (total ? static_cast<float>(done) / total : 1.0f);
                    } else {
                        ui_state.status = macky::L("sims2.boot.shaders_n", {st.translated_ok});
                        ui_state.detail = macky::L("sims2.boot.shader_script", {done, total});
                        ui_state.progress = 0.20f + 0.07f * (total ? static_cast<float>(done) / total : 1.0f);
                    }
                    DrawUiFrame(device, ui_tex, kPxWidth, kPxHeight, kPxScale, ui_state);
                });
        }
    }

    // Step 3: Load & probe Sims2EP9.exe via X86HybridExecutor
    ui_state.status = macky::L("sims2.boot.loading_exe");
    ui_state.progress = 0.58f;
    DrawUiFrame(device, ui_tex, kPxWidth, kPxHeight, kPxScale, ui_state);

    std::string exe_path;
    if (!exe_override.empty() && fs::exists(exe_override, ec)) {
        exe_path = exe_override;
    } else {
        const std::vector<std::string> exe_candidates = DetectExeCandidates();
        for (const auto& c : exe_candidates) {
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
    if (!exe_path.empty()) {
        const auto info = macky::sources::InspectExe(exe_path);
        exe_sha256 = info.ok ? info.sha256 : std::string();
        const sims2::KnownExe* known = exe_sha256.empty() ? nullptr : sims2::FindKnownExe(exe_sha256);
        steam_exe = known && known->kind == sims2::SourceKind::Steam;
        if (steam_exe) {
            // Its own copy's data: <root>/EP9/TSBin/Sims2EP9.exe -> <root>, Legacy layout.
            const std::string steam_root = fs::path(exe_path).parent_path().parent_path().parent_path().string();
            if (steam_root != game_root) {
                std::cout << "[TheSims2] exe de Steam: datos de su propia copia " << steam_root << "\n";
                macky::Win32Vfs::Instance().SetGameRoot(steam_root);
                SeedSims2Registry(steam_root, false, sims2::RegistryFor(lang_code));
            }
        }
    }
    const std::string coverage_dir = state_dir + "/" + sims2::CoverageDirName(exe_sha256);
    if (coverage_cfg && !std::getenv("MACKY_COVERAGE")) ::setenv("MACKY_COVERAGE", coverage_dir.c_str(), 1);

    // "Preparing the game" (prepare_screen.cpp): module for this exe, built locally from the bundle's coverage.
    // An explicit --native-module / native_module= path wins and skips it.
    if (!exe_path.empty() && native_module.empty() && !no_native_module && !no_prepare) {
        sims2::PrepareParams pp;
        pp.exe_path = exe_path;
        pp.state_dir = state_dir;
        pp.local_coverage_dir = coverage_dir;
        pp.module_path = state_dir + "/" + sims2::NativeModuleName(exe_sha256);
        if (steam_exe) pp.image_snapshot = macky::DecryptedSnapshotPath(state_dir, exe_sha256);
        pp.draw = [&](const macky::boot_screen::State& st) { DrawUiFrame(device, ui_tex, kPxWidth, kPxHeight, kPxScale, st); };
        const sims2::PrepareOutcome po = sims2::PrepareGame(pp);
        native_module = po.native_module;
        if (po.quit) {
            SDL_EnableScreenSaver();
            SDL_Quit();
            return 0;
        }
    }

    std::string hybrid_summary = macky::L("sims2.hybrid.no_exe");
    bool hybrid_clean_exit = false; // the game quit by itself (ExitProcess from its own menu)
    if (!exe_path.empty()) {
        std::atomic<bool> hybrid_done{false};
        std::mutex frame_mutex;
        // Presentation (macky::present::DirectPresent): normal play presents the game's back buffer straight to
        // the window's CAMetalLayer on the GPU and the host draws only the loading screen; MACKY_PRESENT_CPU=1
        // or no layer: the frame is read back to the CPU by SetPresentFrameCallback and redrawn by the host.
        macky::present::DirectPresent presenter(window);
        const bool direct_present = presenter.Direct();
        std::cout << "[TheSims2] presentacion: " << (direct_present ? "directa en la CAMetalLayer (GPU)" : "copia a CPU (MACKY_PRESENT_CPU)") << "\n";
        // CPU path only.
        std::vector<uint32_t> live_pixels;
        uint32_t live_w = 0, live_h = 0;
        std::atomic<uint64_t> live_frame_seq{0};
        std::atomic<macky::X86HybridExecutor*> active_exec{nullptr};

        // Dev console (View > Consola de desarrollo): only exists with dev_console=1 in launch.cfg or
        // MACKY_DEV_CONSOLE=1; otherwise Install() does nothing.
        {
            macky::devconsole::Options dc;
            dc.app_name = "The Sims 2";
            dc.enabled_by_config = dev_console_cfg;
            // The game paces Present at a fixed 60 Hz: budget against that, not the display refresh
            // (0 = MainDisplayRefreshHz, so a 120 Hz ProMotion screen would flag every frame as late).
            dc.frame_budget_ms = 1000.0 / 60.0;
            dc.probe = [&active_exec]() {
                macky::devconsole::ProbeSample p;
                if (auto* e = active_exec.load(std::memory_order_acquire)) {
                    const auto lp = e->ProbeLive();
                    p.active = true;
                    p.steps = lp.steps;
                    p.last_pc = lp.last_eip;
                    p.has_pc = lp.last_eip != 0;
                    p.arch = macky::devconsole::Arch::kX86;
                    p.native_calls = lp.native_calls;
                }
                return p;
            };
            macky::devconsole::Install(dc);
        }
        // Help > "Enviar datos de rendimiento...": zip on the Desktop with pso_user.tsv, the coverage map,
        // the exe's SHA-256 and a log without personal paths (the user sends it; no network).
        {
            macky::diag::Options dg;
            dg.app_name = "The Sims 2";
            dg.exe_path = exe_path;
            dg.shader_cache_dir = app_support_dir + "/shader_cache";
            const char* cov_env = std::getenv("MACKY_COVERAGE");
            dg.coverage_dir = (cov_env && *cov_env) ? cov_env : coverage_dir;
            dg.extra_info = {{"game", "sims2-mac"}};
            macky::diag::Install(dg);
        }
        // Opt-in shared build cache + signed seed downloads (macky-core shared_cache.hpp): asks once, uploads the
        // delta on a clean exit. Off while cache_url is empty.
        {
            macky::shared_cache::Options t;
            t.game_id = "sims2-mac";
            t.app_name = "The Sims 2";
            t.exe_path = exe_path;
            t.state_dir = home + "/Library/Application Support/MackyGames/TheSims2";
            t.shader_cache_dir = app_support_dir + "/shader_cache";
            const char* cov_env = std::getenv("MACKY_COVERAGE");
            t.coverage_dir = (cov_env && *cov_env) ? cov_env : coverage_dir;
            t.endpoint_url = cache_url;
            t.seed_public_key_hex = kSeedPublicKeyHex;
            // {game_id} and {exe_sha256} are filled in by Install once the exe hash is known.
            t.seed_base_url = !semilla_url.empty() ? semilla_url : cache_url.empty() ? "" : cache_url + "/v1/seed/{game_id}/{exe_sha256}/";
            macky::shared_cache::Install(t);
        }
        // Help > "Language…": reopen the picker (the choice applies on the next launch).
        macky::locale::InstallMenu();
        // Worker milestones shown on the loading screen: 0 read PE, 1 map + Win32 setup, 2 engine running.
        std::atomic<int> boot_phase{0};

        std::thread worker([&]() {
            macky::PeImage pe;
            if (pe.LoadFromFile(exe_path)) {
                boot_phase.store(1, std::memory_order_release);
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
                    const GameContent gc = GameContentSize(kWidth, kHeight, kWidth, kHeight);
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
                    boot_phase.store(2, std::memory_order_release);
                    if (steam_exe) {
                        sims2::SteamGuestSetup sg;
                        sg.state_dir = state_dir;
                        sg.exe_sha256 = exe_sha256;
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
                            std::cout << "[TheSims2] modulo nativo: " << exec.LiftedFunctionCount()
                                      << " funciones ARM64 (" << native_module << ")\n";
                        } else {
                            std::cerr << "[TheSims2] modulo nativo no cargado, todo va al interprete: " << module_error << "\n";
                        }
                    }
                    const auto run_start = std::chrono::steady_clock::now();
                    auto hres = exec.RunFromEntry(step_budget);
                    {
                        const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - run_start).count();
                        std::cout << "[TheSims2] x86: " << hres.steps_executed << " pasos en " << secs << " s";
                        if (exec.LiftedFunctionCount() > 0) {
                            const auto& ls = exec.GetLiftedStats();
                            std::cout << " | native_calls=" << ls.native_calls << " interp_fallbacks=" << ls.interp_handoffs
                                      << " import_calls=" << ls.import_calls << " interp_steps=" << ls.interp_steps
                                      // Lifted frames the guest left without RET: by return (cheap) / by host C++ throw.
                                      << " abandon_ret=" << ls.abandon_returns << " abandon_throw=" << ls.abandon_throws
                                      << " outer_ret=" << ls.outer_returns << " outer_throw=" << ls.outer_throws
                                      << " lifted_unwind_throw=" << ls.unwind_throws;
                        }
                        std::cout << "\n";
                    }
                    if (hres.halted_cleanly) {
                        hybrid_clean_exit = true;
                        hybrid_summary = macky::L("sims2.hybrid.ok", {hres.steps_executed});
                    } else {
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

        // Keyboard: macky::win32kbd maps SDL scancodes (HID usages) to VK/scancode/lParam like
        // Windows and turns SDL text into WM_CHAR in cp1252 (see macky/win32_keyboard.hpp).
        macky::win32kbd::HostKeyboard host_kbd;
        host_kbd.SetProfile(macky::win32kbd::KeyboardProfile::Sims2Mac()); // Aspyr key messages + Cmd as Ctrl, Cmd+Shift+Z redo
        std::vector<macky::win32kbd::PostedMessage> kbd_out;
        auto sync_lock_toggles = [&](macky::X86HybridExecutor* ex) {
            const SDL_Keymod mods = SDL_GetModState();
            ex->SetHostKeyToggle(macky::win32kbd::VK_CAPITAL, (mods & KMOD_CAPS) != 0);
            ex->SetHostKeyToggle(macky::win32kbd::VK_NUMLOCK, (mods & KMOD_NUM) != 0);
        };

        macky::IDirect3DTexture9* game_tex = nullptr;
        uint32_t game_tex_w = 0, game_tex_h = 0;
        uint64_t uploaded_seq = 0;
        // --skip-intro with direct presentation: Space after this many drawn Presents (the CPU path counts
        // frames read back every 33 ms, about every second Present at 60 Hz: 3, 12, 25 there are 6, 24, 50 here).
        constexpr uint64_t kSkipIntroAt[3] = {6, 24, 50};
        size_t next_skip = 0;
        bool left_is_right = false; // current left-button press is a Ctrl+click standing in for the right button
        float wheel_accum = 0.0f;   // fractional WHEEL_DELTA units not yet sent
        const auto worker_start = std::chrono::steady_clock::now();
        HostCursorPresenter cursor;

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
        // A click at game client coordinates, as the guest sees it (MACKY_AUTOCLICK and the test script's clic).
        auto post_click = [](macky::X86HybridExecutor* ex, uint32_t x, uint32_t y, int button) {
            const uint32_t lp = (y << 16) | (x & 0xFFFFu);
            const bool right = button == 1;
            ex->PostHostWindowEvent(0x0200u, 0u, lp);                                  // WM_MOUSEMOVE
            ex->PostHostWindowEvent(right ? 0x0204u : 0x0201u, right ? 0x0002u : 0x0001u, lp); // WM_L/RBUTTONDOWN
            ex->PostHostWindowEvent(right ? 0x0205u : 0x0202u, 0u, lp);              // WM_L/RBUTTONUP
        };

        // Closing (red button, Cmd+Q, app menu "Salir": SDL reports all three as SDL_QUIT). The game decides, as on
        // Windows: every request posts WM_CLOSE (0x10) to its window, even when it is slow; its wndproc
        // (0x6973d0 -> 0x696350) raises CanvasCloseEvent and the game's own quit dialog answers; with no listener it
        // hides the window and quits by itself. Nothing that could lose a save is forced without the user: if the game
        // stops reading messages for 10 s after the close (MessagePumpCount frozen), or the user insists, a native dialog asks ("seguir esperando"
        // by default / "cerrar sin guardar"). Only SIGTERM/SIGINT or that answer force the stop; always flushing first.
        macky::InstallTerminationSignals();
        macky::CloseRequestPolicy close_policy;
        const auto close_t0 = std::chrono::steady_clock::now();
        auto now_ms = [&]() {
            return static_cast<uint64_t>(
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - close_t0).count());
        };
        bool force_pending = false;           // stop wanted but the executor does not exist yet
        uint64_t force_deadline_ms = 0;       // after this, a stop the guest never honors ends the process
        std::unique_ptr<macky::NativeAlertSession> close_dialog;  // non-blocking: the game keeps running behind it
        auto force_quit = [&](const char* why) {
            std::cerr << "[TheSims2] cierre forzado: " << why << "\n";
            macky::Win32Registry::Instance().FlushHkcu();
            close_dialog.reset();
            user_quit = true;
            force_pending = true;
            force_deadline_ms = now_ms() + 15000;
        };
        auto open_close_dialog = [&]() {
            std::cerr << "[TheSims2] el juego no atiende el cierre: preguntando al usuario\n";
            macky::MsgBoxSpec spec;
            spec.buttons = {{macky::kIdCancel, nullptr, false}, {macky::kIdAbort, nullptr, true}};
            const std::string wait_label = macky::L("macky.close.wait");
            const std::string force_label = macky::L("macky.close.force");
            spec.buttons[0].label = wait_label.c_str();
            spec.buttons[1].label = force_label.c_str();
            spec.default_index = 0;           // the safe option
            spec.escape_id = macky::kIdCancel; // Esc = keep waiting
            spec.icon = macky::MsgBoxIcon::Warning;
            close_dialog = std::make_unique<macky::NativeAlertSession>(
                macky::L("macky.close.body"), macky::L("macky.close.title", {std::string("The Sims 2")}), spec);
        };
        auto handle_close_action = [&](macky::CloseRequestPolicy::Action a, macky::X86HybridExecutor* ex, const char* why) {
            using Act = macky::CloseRequestPolicy::Action;
            if (a == Act::ForceQuit) {
                force_quit(why);
            } else if (a == Act::AskUser) {
                open_close_dialog();
            } else if (a == Act::DismissAsk) {
                std::cerr << "[TheSims2] el juego volvio a leer mensajes: se cierra la pregunta sin forzar\n";
                close_dialog.reset();
                SDL_FlushEvent(SDL_QUIT);
            } else if (a == Act::PostClose && ex) {
                std::cerr << "[TheSims2] cierre pedido: WM_CLOSE al juego\n";
                ex->PostHostWindowEvent(macky::kWmClose, 0u, 0u);
            }
        };

        // MACKY_GUION=<archivo>: in-game test script (macky/guion.hpp, docs/guion.md in macky-core). Off when unset.
        // Every hook waits for the executor (false / 0 until the game runs), so a script may start right away.
        std::unique_ptr<macky::guion::Runner> guion;
        {
            auto exec_now = [&]() { return active_exec.load(std::memory_order_acquire); };
            macky::guion::Hooks gh;
            gh.game_seconds = [exec_now]() {
                auto* ex = exec_now();
                return ex ? static_cast<double>(ex->PeekVirtualMicros()) / 1e6 : 0.0;
            };
            gh.drawn_frames = [exec_now]() -> uint64_t {
                auto* ex = exec_now();
                return ex ? ex->PresentCountersNow().drawn_presents : 0;
            };
            gh.last_frame_draws = [exec_now]() -> uint64_t {
                auto* ex = exec_now();
                return ex ? ex->PresentCountersNow().last_draws : 0;
            };
            gh.click = [exec_now, post_click](int x, int y, int button) {
                auto* ex = exec_now();
                if (!ex) return false;
                post_click(ex, static_cast<uint32_t>(x), static_cast<uint32_t>(y), button);
                return true;
            };
            // Keys and text go through SDL's queue, so they take the same path as the real keyboard (host_kbd).
            gh.key = [exec_now, k = macky::guion::SdlKeyHook()](const std::string& name) { return exec_now() && k(name); };
            gh.text = [exec_now, t = macky::guion::SdlTextHook()](const std::string& text) { return exec_now() && t(text); };
            gh.state = [exec_now](const std::string& name) -> int {
                auto* ex = exec_now();
                if (name == "juego") return ex ? 1 : 0;                                             // executor running
                if (name == "dibujando") return ex && ex->PresentCountersNow().drawn_presents > 0 ? 1 : 0; // first drawn frame
                return -1;
            };
            gh.request_frame = [exec_now](macky::guion::FrameCallback cb) {
                auto* ex = exec_now();
                if (!ex) return false;
                ex->RequestFrameCapture(std::move(cb));
                return true;
            };
            // The script's 'salir' (and any failure) stops the game the way SIGTERM does (flush HKCU, stop the
            // emulator, coverage written): a WM_CLOSE could open the game's own "quit?" dialog and wait forever.
            gh.quit = [&force_quit]() { force_quit("guion"); };
            guion = macky::guion::FromEnv(std::move(gh));
        }

        while (!hybrid_done.load()) {
            cursor.Update();
            if (guion) guion->Tick();
            {
                auto* cex = active_exec.load(std::memory_order_acquire);
                const uint64_t pump = cex ? cex->MessagePumpCount() : 0;
                if (macky::TerminationRequested()) {
                    handle_close_action(close_policy.OnSignal(), cex, "senal del sistema");
                } else {
                    handle_close_action(close_policy.Tick(now_ms(), pump), cex, "");
                }
                if (close_dialog) {
                    const int answer = close_dialog->Poll();
                    if (answer != 0) {
                        close_dialog.reset();
                        SDL_FlushEvent(SDL_QUIT); // clicks made while the dialog was open are not new requests
                        handle_close_action(close_policy.OnDialogAnswer(now_ms(), answer == macky::kIdAbort, hybrid_done.load()),
                                            cex, "el usuario eligio cerrar sin guardar");
                    }
                }
                if (force_pending && cex) {
                    cex->RequestStop();
                    force_pending = false;
                }
                if (force_deadline_ms != 0 && now_ms() > force_deadline_ms) {
                    std::cerr << "[TheSims2] el emulador no se detuvo en 15 s, salida inmediata\n";
                    macky::Win32Registry::Instance().FlushHkcu();
                    std::_Exit(0);
                }
            }
            if (next_autoclick < autoclicks.size()) {
                if (auto* ex = active_exec.load(std::memory_order_acquire)) {
                    const AutoClick& c = autoclicks[next_autoclick];
                    if (static_cast<double>(ex->PeekVirtualMicros()) / 1e6 >= c.t) {
                        post_click(ex, c.x, c.y, 0);
                        std::fprintf(stderr, "[autoclick] t=%.3fs (%u,%u)\n", c.t, c.x, c.y);
                        ++next_autoclick;
                    }
                }
            }
            SDL_Event event{};
            // With the close dialog open its modal session reads the events: SDL must not take them.
            while (!close_dialog && SDL_PollEvent(&event)) {
                auto* ex = active_exec.load(std::memory_order_acquire);
                if (event.type == SDL_QUIT) {
                    // No executor yet (still loading): nothing for the game to decide, the stop is immediate.
                    const auto act = ex ? close_policy.OnCloseRequest(now_ms(), ex->MessagePumpCount()) : close_policy.OnSignal();
                    handle_close_action(act, ex, "cierre durante la carga");
                    break;
                } else if (ex && (event.type == SDL_KEYDOWN || event.type == SDL_KEYUP)) {
                    kbd_out.clear();
                    host_kbd.OnKey(static_cast<unsigned>(event.key.keysym.scancode), event.type == SDL_KEYDOWN,
                                   event.key.repeat != 0, kbd_out);
                    // Cmd+A (Cmd alone, as the guest's Ctrl): the game has no select all, so its A key goes
                    // away and the host posts the steps that select the text (sims2::SelectAllSequence).
                    const SDL_Keymod mods = SDL_GetModState();
                    if (event.key.keysym.scancode == SDL_SCANCODE_A && host_kbd.profile().cmd_as_ctrl &&
                        (mods & KMOD_GUI) && !(mods & (KMOD_SHIFT | KMOD_ALT | KMOD_CTRL))) {
                        kbd_out.erase(std::remove_if(kbd_out.begin(), kbd_out.end(), [](const auto& m) {
                                          return (m.message == 0x0100u || m.message == 0x0101u) && m.wparam == 'A';
                                      }), kbd_out.end());
                        if (event.type == SDL_KEYDOWN && event.key.repeat == 0) {
                            for (const auto& m : sims2::SelectAllSequence())
                                kbd_out.push_back({m.message, m.wparam, m.lparam});
                        }
                    }
                    for (const auto& m : kbd_out) ex->PostHostWindowEvent(m.message, m.wparam, m.lparam);
                    sync_lock_toggles(ex);
                } else if (ex && event.type == SDL_TEXTINPUT) {
                    kbd_out.clear();
                    host_kbd.OnText(event.text.text, kbd_out);
                    for (const auto& m : kbd_out) ex->PostHostWindowEvent(m.message, m.wparam, m.lparam);
                } else if (ex && event.type == SDL_WINDOWEVENT &&
                           (event.window.event == SDL_WINDOWEVENT_FOCUS_GAINED ||
                            event.window.event == SDL_WINDOWEVENT_FOCUS_LOST)) {
                    // WM_ACTIVATEAPP: wParam 1 = this app is now active, 0 = another app took focus.
                    const bool gained = event.window.event == SDL_WINDOWEVENT_FOCUS_GAINED;
                    if (!gained) { // keys released while in the background would stay down for the game
                        kbd_out.clear();
                        host_kbd.OnFocusLost(kbd_out);
                        for (const auto& m : kbd_out) ex->PostHostWindowEvent(m.message, m.wparam, m.lparam);
                    } else {
                        sync_lock_toggles(ex);
                    }
                    ex->PostHostWindowEvent(0x001Cu, gained ? 1u : 0u, 0u);
                } else if (ex && event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_LEAVE) {
                    // The pointer left the window: the TrackMouseEvent shim turns this into the WM_MOUSELEAVE
                    // the game asked for (0x694fbe), once per request (see x86_shims_win32_wnd.hpp).
                    ex->PostHostWindowEvent(0x02A3u, 0u, 0u);
                } else if (ex && (event.type == SDL_MOUSEMOTION || event.type == SDL_MOUSEBUTTONDOWN ||
                                  event.type == SDL_MOUSEBUTTONUP || event.type == SDL_MOUSEWHEEL)) {
                    // Game client coordinates: the part of the frame the game's window covers.
                    // Size of the game's back buffer: the last Present's (direct path) or the uploaded texture's.
                    uint32_t fw = game_tex_w ? game_tex_w : 800u;
                    uint32_t fh = game_tex_h ? game_tex_h : 600u;
                    if (direct_present) {
                        fw = presenter.FrameWidth() ? presenter.FrameWidth() : kWidth; // before the first Present the game's desktop is the window
                        fh = presenter.FrameHeight() ? presenter.FrameHeight() : kHeight;
                    }
                    const GameContent gc = GameContentSize(fw, fh, kWidth, kHeight);
                    const uint32_t gw = gc.w;
                    const uint32_t gh = gc.h;
                    // SDL reports window points (kWidth x kHeight logical, not Retina pixels); map
                    // them through the same viewport we draw.
                    int win_w = 0, win_h = 0;
                    SDL_GetWindowSize(window, &win_w, &win_h);
                    // Direct path: the GPU stretches the presented part of the back buffer over the whole
                    // drawable, so the viewport is the window. That part is the source rect set at attach
                    // (the client area, without the engine's 10 px margin), not the whole back buffer:
                    // mapping by the back buffer put the hit point up to 10 px below the pointer, worst at
                    // the bottom and right edges (the family name field sat 10 pt above its picture).
                    // In native full screen the GPU keeps that part's proportions: the viewport is the same
                    // rectangle (macky::present::ShownRect), the whole window when the shapes match (the
                    // usual case: the window has the full-screen area's shape), with bars otherwise.
                    const bool direct_live = direct_present && presenter.GameOnScreen();
                    uint32_t shown_w = fw, shown_h = fh;
                    bool full_screen = false;
                    if (direct_live) {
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
                    float mx = 0.0f, my = 0.0f;
                    if (event.type == SDL_MOUSEMOTION) {
                        mx = static_cast<float>(event.motion.x);
                        my = static_cast<float>(event.motion.y);
                    } else if (event.type == SDL_MOUSEWHEEL) {
                        mx = static_cast<float>(event.wheel.mouseX);
                        my = static_cast<float>(event.wheel.mouseY);
                    } else {
                        mx = static_cast<float>(event.button.x);
                        my = static_cast<float>(event.button.y);
                    }
                    const bool inside = mx >= vp.x && mx < vp.x + vp.w && my >= vp.y && my < vp.y + vp.h;
                    if (!inside && (event.type == SDL_MOUSEBUTTONDOWN || event.type == SDL_MOUSEWHEEL)) {
                        continue; // clicks and scrolls on the black bars don't reach the game
                    }
                    uint32_t gx = static_cast<uint32_t>(std::clamp<int>(static_cast<int>((mx - vp.x) * gw / vp.w), 0, static_cast<int>(gw - 1)));
                    uint32_t gy = static_cast<uint32_t>(std::clamp<int>(static_cast<int>((my - vp.y) * gh / vp.h), 0, static_cast<int>(gh - 1)));
                    if (direct_live) {
                        macky::present::MapWindowPointToGame(mx, my, static_cast<float>(win_w), static_cast<float>(win_h), shown_w, shown_h,
                                                             gw, gh, full_screen, gx, gy);
                    }
                    const uint32_t lp = (gy << 16) | (gx & 0xFFFFu);
                    const uint32_t held = SDL_GetMouseState(nullptr, nullptr);
                    if (event.type == SDL_MOUSEMOTION) {
                        ex->PostHostWindowEvent(0x0200u, MouseKeyFlags(event.motion.state, left_is_right), lp);
                    } else if (event.type == SDL_MOUSEWHEEL) {
                        // WM_MOUSEWHEEL: HIWORD(wParam) = signed delta in WHEEL_DELTA (120) units,
                        // positive = away from the user; lParam = screen coordinates (the guest's
                        // desktop and client origin coincide, so the game-space point is used).
                        // Trackpads send fractional steps: accumulate them so slow pinches/scrolls still zoom.
                        const float dir = (event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) ? -1.0f : 1.0f;
                        wheel_accum += event.wheel.preciseY * dir * 120.0f;
                        const int delta = static_cast<int>(wheel_accum);
                        if (delta != 0) {
                            wheel_accum -= static_cast<float>(delta);
                            const int16_t d16 = static_cast<int16_t>(std::clamp(delta, -32768, 32767));
                            const uint32_t wp = (static_cast<uint32_t>(static_cast<uint16_t>(d16)) << 16) |
                                                (MouseKeyFlags(held, left_is_right) & 0xFFFFu);
                            ex->PostHostWindowEvent(0x020Au, wp, lp);
                        }
                    } else {
                        const bool down = event.type == SDL_MOUSEBUTTONDOWN;
                        uint8_t button = event.button.button;
                        // Mac trackpads: Ctrl + click is a right click. The release follows the press
                        // even if Ctrl is let go first, so the game never sees a stuck button.
                        if (button == SDL_BUTTON_LEFT) {
                            if (down) left_is_right = (SDL_GetModState() & KMOD_CTRL) != 0;
                            if (left_is_right) button = SDL_BUTTON_RIGHT;
                            if (!down) left_is_right = false;
                        }
                        uint32_t mk = MouseKeyFlags(held, left_is_right && down);
                        if (down) mk |= (button == SDL_BUTTON_LEFT) ? 0x0001u : (button == SDL_BUTTON_RIGHT) ? 0x0002u
                                      : (button == SDL_BUTTON_MIDDLE) ? 0x0010u : 0u; // the pressed button is held
                        if (button == SDL_BUTTON_LEFT) {
                            ex->PostHostWindowEvent(down ? 0x0201u : 0x0202u, mk, lp);       // WM_LBUTTONDOWN/UP
                        } else if (button == SDL_BUTTON_RIGHT) {
                            ex->PostHostWindowEvent(down ? 0x0204u : 0x0205u, mk, lp);       // WM_RBUTTONDOWN/UP
                        } else if (button == SDL_BUTTON_MIDDLE) {
                            ex->PostHostWindowEvent(down ? 0x0207u : 0x0208u, mk, lp);       // WM_MBUTTONDOWN/UP
                        }
                    }
                }
            }

            if (direct_present) {
                if (auto* ex = active_exec.load(std::memory_order_acquire)) {
                    // From the first drawn frame the game owns the layer: the host never presents there again.
                    presenter.Update(ex);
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
                // Back buffer is kPxWidth x kPxHeight pixels; keep the aspect ratio of the game's
                // client area inside it and show only that area of the frame.
                const GameContent gc = GameContentSize(game_tex_w, game_tex_h, kWidth, kHeight);
                const Viewport vp = GameViewport(static_cast<float>(kPxWidth), static_cast<float>(kPxHeight), gc,
                                                 game_tex_w, game_tex_h);
                PresentTexturedQuad(device, game_tex, vp.w / kPxWidth, vp.h / kPxHeight,
                                    static_cast<float>(gc.w) / game_tex_w, static_cast<float>(gc.h) / game_tex_h);
            } else {
                // Live milestone while the worker runs; the engine phase pulses and counts seconds
                // until the first Present arrives, so a long boot never looks frozen.
                const float t = std::chrono::duration<float>(std::chrono::steady_clock::now() - worker_start).count();
                const int phase = boot_phase.load(std::memory_order_acquire);
                ui_state.pulse = 0.5f + 0.5f * std::sin(t * 3.9f);
                if (phase == 0) {
                    ui_state.status = macky::L("sims2.boot.loading_exe");
                    ui_state.detail = fs::path(exe_path).filename().string();
                    ui_state.progress = 0.60f;
                } else if (phase == 1) {
                    ui_state.status = macky::L("sims2.boot.win32_env");
                    ui_state.detail = macky::L("sims2.boot.mapping");
                    ui_state.progress = 0.68f;
                } else {
                    ui_state.status = macky::L("sims2.boot.engine");
                    ui_state.detail = macky::L("sims2.boot.first_frame", {static_cast<int>(t)});
                    ui_state.progress = 0.74f + 0.24f * (1.0f - std::exp(-t / 45.0f));
                }
                DrawUiFrame(device, ui_tex, kPxWidth, kPxHeight, kPxScale, ui_state);
            }
            SDL_Delay(16);
        }
        close_dialog.reset(); // the game ended while the question was open: nothing left to ask
        worker.join();
        cursor.Reset();
        if (game_tex) game_tex->Release();
    }

    // Step 4: Ready state
    const uint32_t ram_mb = static_cast<uint32_t>(mem.dwTotalPhys / (1024 * 1024));
    const uint32_t vram_mb = device->GetAvailableTextureMem() / (1024 * 1024);
    ui_state.status = macky::L("sims2.boot.ready", {shader_stats.translated_ok, hybrid_summary});
    const std::string audio_layout = speaker_cfg == macky::DSSPEAKER_7POINT1 ? "7.1" : (speaker_cfg == macky::DSSPEAKER_5POINT1 ? "5.1" : macky::L("sims2.audio.stereo"));
    ui_state.detail = macky::L("sims2.boot.ready_detail", {ram_mb, vram_mb, audio_layout});
    ui_state.progress = 1.0f;
    ui_state.pulse = 0.0f;
    DrawUiFrame(device, ui_tex, kPxWidth, kPxHeight, kPxScale, ui_state);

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
        DrawUiFrame(device, ui_tex, kPxWidth, kPxHeight, kPxScale, ui_state);
        ++frames;
        if ((smoke_test || run_full_hybrid) && frames >= 3) {
            running = false;
        }
    }

    if (ui_tex) ui_tex->Release();
    if (dsound) dsound->Release();
    device->Release();
    d3d->Release();
    if (!smoke_test && !run_full_hybrid) macky::RememberFullscreen(window, state_dir); // next start: same state
    SDL_DestroyWindow(window);
    SDL_EnableScreenSaver();
    SDL_Quit();
    macky::Win32Registry::Instance().FlushHkcu();
    if (hybrid_clean_exit || user_quit) macky::shared_cache::MarkCleanExit(); // the exit hook uploads after the coverage map is written
    return 0;
}
