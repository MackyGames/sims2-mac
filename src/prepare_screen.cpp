#include "sims2/prepare_screen.hpp"

#include "macky/d3d9.hpp"
#include "macky/locale.hpp"
#include "macky/image_snapshot.hpp"
#include "macky/prepare.hpp"
#include "macky/x86_lifter.hpp"

#include <SDL2/SDL.h>
#include <mach-o/dyld.h>

#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <thread>

namespace fs = std::filesystem;

namespace sims2 {
namespace {

// <app>/Contents/MacOS/TheSims2 -> <app>/Contents
std::string ContentsDir() {
    char buf[4096];
    uint32_t n = sizeof(buf);
    if (_NSGetExecutablePath(buf, &n) != 0) return "";
    std::error_code ec;
    const fs::path exe = fs::weakly_canonical(buf, ec);
    return exe.parent_path().parent_path().string();
}

std::string Minutes(double eta_s) {
    return eta_s < 60.0 ? macky::L("macky.prepare.eta_short") : macky::L("macky.prepare.eta", {static_cast<int>(std::ceil(eta_s / 60.0))});
}

std::string StageText(const macky::prepare::Progress& p) {
    using macky::prepare::Stage;
    switch (p.stage) {
        case Stage::Compiling: return macky::L("macky.prepare.stage_native", {p.done, p.total});
        case Stage::Linking: return macky::L("macky.prepare.stage_linking");
        default: return macky::L("macky.prepare.stage_analyzing");
    }
}

}  // namespace

PrepareOutcome PrepareGame(const PrepareParams& params) {
    PrepareOutcome out;
    const char* off = std::getenv("MACKY_PREPARE");
    if (off && std::string(off) == "0") { out.summary = "preparar: desactivado (MACKY_PREPARE=0)"; return out; }

    const std::string contents = ContentsDir();
    macky::prepare::Options o;
    o.game_id = "TheSims2";
    o.state_dir = params.state_dir;
    o.exe_path = params.exe_path;
    const char* helper_env = std::getenv("MACKY_RECOMP");  // development: a macky_recomp outside the bundle
    o.helper_path = helper_env && *helper_env ? helper_env : (contents.empty() ? "" : contents + "/Helpers/macky_recomp");
    o.bundle_coverage_root = contents.empty() ? "" : contents + "/Resources/coverage";
    o.local_coverage_dir = params.local_coverage_dir;
    o.module_path = params.module_path.empty() ? params.state_dir + "/sims2_native.dylib" : params.module_path;
    if (params.image_snapshot.empty()) {
        o.recomp_args = {"--lift-section", ".securom"};  // SecuROM's relocated functions in the rld-s2mg exe
    } else {
        // Steam (SteamStub): the code exists only as the DRM decrypts it in memory. Without that snapshot
        // (first launch, before the license was validated) there is nothing to lift yet.
        std::error_code snap_ec;
        if (!std::filesystem::exists(params.image_snapshot, snap_ec)) {
            out.summary = "preparar: sin codigo descifrado todavia (se guarda en el primer arranque validado por Steam)";
            return out;
        }
        o.recomp_args = {"--image-snapshot", params.image_snapshot};
        const std::string exe = params.exe_path, snap_path = params.image_snapshot;
        o.image_hash = [exe, snap_path]() -> uint32_t {
            macky::PeImage pe;
            macky::ImageSnapshot snap;
            if (!pe.LoadFromFile(exe) || !macky::ReadImageSnapshot(snap_path, &snap) || !macky::ApplyImageSnapshot(pe, snap)) return 0u;
            return macky::X86StaticLifter::ImageCodeHash(pe);
        };
    }

    auto prep_owner = std::make_unique<macky::prepare::Preparer>(o);
    macky::prepare::Preparer& prep = *prep_owner;
    const macky::prepare::Plan plan = prep.Evaluate();
    out.native_module = plan.module_to_load;
    out.summary = "preparar: " + plan.note;
    std::cout << "[TheSims2] " << out.summary << "\n";

    if (plan.build_possible && !plan.must_wait) {  // an older module works: build for the next start
        if (prep.Start()) {
            std::cout << "[TheSims2] preparar: compilando el modulo nativo en segundo plano (se activa en el proximo arranque)\n";
            prep_owner.release();  // lives until the process ends (the build keeps going while the game runs)
        }
        return out;
    }

    macky::boot_screen::State ui;
    bool tools_prompted = false;
    if (plan.tools_missing) {
        // Without the Command Line Tools the game still runs (interpreter, slower): explain once, wait for a key.
        ui.status = macky::L("macky.prepare.title");
        ui.detail = macky::L("macky.prepare.tools_why");
        ui.progress = 0.0f;
        bool waiting = true;
        while (waiting) {
            ui.pulse = 0.5f + 0.5f * std::sin(SDL_GetTicks() / 250.0f);
            if (params.draw) params.draw(ui);
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_QUIT) { out.quit = true; return out; }
                if (e.type != SDL_KEYDOWN) continue;
                if (e.key.keysym.sym == SDLK_SPACE) waiting = false;
                else if (e.key.keysym.sym == SDLK_i && !tools_prompted) {
                    tools_prompted = macky::prepare::RequestToolchainInstall();
                    ui.detail = macky::L("macky.prepare.tools_waiting") + " " + macky::L("macky.prepare.tools_missing");
                }
            }
            if (tools_prompted) {  // re-check every ~2 s: once installed, build right away
                static auto last = std::chrono::steady_clock::now();
                if (std::chrono::steady_clock::now() - last > std::chrono::seconds(2)) {
                    last = std::chrono::steady_clock::now();
                    const macky::prepare::Plan again = prep.Evaluate();
                    if (again.must_wait) { return PrepareGame(params); }  // tools are there now
                }
            }
            SDL_Delay(30);
        }
        out.summary += " | sin Command Line Tools: interprete";
        return out;
    }
    if (!plan.must_wait) return out;  // nothing to build or nothing buildable (no coverage yet)

    // First run: progress screen until the module exists, or the user picks "play now (slower)".
    if (!prep.Start()) { out.summary += " | no se pudo iniciar la compilacion: interprete"; return out; }
    bool play_now = false;
    macky::prepare::Progress p;
    do {
        p = prep.Poll();
        ui.status = macky::L("macky.prepare.title") + "  " + StageText(p);
        std::string detail;
        detail = (p.eta_s >= 0.0 ? Minutes(p.eta_s) : macky::L("sims2.boot.prepare_first_time")) + " · ";
        detail += macky::L("macky.prepare.play_now");
        ui.detail = detail;
        ui.progress = p.fraction;
        ui.pulse = 0.5f + 0.5f * std::sin(SDL_GetTicks() / 250.0f);
        if (params.draw) params.draw(ui);
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) { prep.Cancel(); out.quit = true; return out; }
            if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_SPACE) play_now = true;
        }
        if (!p.finished) SDL_Delay(50);
    } while (!p.finished && !play_now);

    if (play_now && !p.finished) {
        // The helper keeps running (low priority) and its module is promoted at the next start.
        prep_owner.release();
        out.summary += " | jugar ya: interprete, el modulo se activa en el proximo arranque";
        return out;
    }
    if (prep.Finish()) {
        out.native_module = prep.ModuleToLoad();
        out.summary += " | modulo nativo listo";
    } else {
        const macky::prepare::Progress end = prep.Poll();
        out.summary += " | fallo: " + end.error;
        std::cerr << "[TheSims2] preparar: " << end.error << "\n";
        ui.status = macky::L("macky.prepare.failed", {end.error.substr(0, 80)});
        ui.detail = "";
        if (params.draw) params.draw(ui);
        SDL_Delay(2500);
    }
    return out;
}

void InstallPipelineProgressTitle(SDL_Window* window) {
    macky::SetPipelinePrepareProgress([window](uint32_t done, uint32_t total) {
        const std::string title = "The Sims 2 — " + macky::L("macky.prepare.stage_pipelines", {done, total});
        SDL_SetWindowTitle(window, done >= total ? "The Sims 2 — MackyGames (Apple Silicon Metal)" : title.c_str());
        SDL_PumpEvents();
    });
}

}  // namespace sims2
