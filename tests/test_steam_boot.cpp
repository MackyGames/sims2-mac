// Sources of the user's copy, and the Steam copy's own boot path, without a window.
//
// 1. DetectInstalls() + InspectExe on whatever this Mac has (prints it; nothing is required).
// 2. If the Steam Legacy Collection is installed (app 3314070 in any Steam library), loads its real
//    Sims2EP9.exe at its preferred base 0xa0000000 and runs the SteamStub 3.1 entry (.bind, 0xa11e1310)
//    under the interpreter for a bounded number of steps: the stub must decrypt and map its DRM module
//    (steamdrmp.dll, export _steam@12) at 0x10000000 and be running inside it. Nothing is written:
//    no code cache, no dialogs (MACKY_MSGBOX=ok), the exe is only read.
//    SIMS2_STEAM_BOOT_FULL=1 runs the whole stub (~1.7 G steps, ~35 s): with no Steam client behind
//    HKCU\Software\Valve\Steam\ActiveProcess it must ask Steam to relaunch the game
//    (ShellExecuteA "open" "steam://run/3314070//") and quit, exactly as on Windows without Steam.
// Without a Steam copy the boot part is skipped (exit 77, ctest SKIP_RETURN_CODE).
#include "sims2/sources.hpp"

#include "macky/pe_loader.hpp"
#include "macky/win32_vfs.hpp"
#include "macky/x86_hybrid.hpp"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kSteamBase = 0xa0000000u;
constexpr uint32_t kBindEntry = 0xa11e1310u;   // AddressOfEntryPoint, inside .bind
constexpr uint32_t kDrmModule = 0x10000000u;   // VirtualAlloc(0x10000000, 0x2d000) by the stub
constexpr uint32_t kDrmModuleSize = 0x2d000u;
// Steps measured on 2026-12-01: the DRM module is mapped at ~57.1 M and its imports resolved by ~59.1 M.
constexpr uint64_t kBoundedSteps = 62000000ull;

bool GuestContains(macky::X86HybridExecutor& ex, uint32_t va, uint32_t size, const char* needle) {
    std::vector<uint8_t> buf(size);
    if (!ex.ReadGuestBytes(va, buf.data(), buf.size())) return false;
    const size_t n = std::strlen(needle);
    for (size_t i = 0; i + n <= buf.size(); ++i)
        if (std::memcmp(&buf[i], needle, n) == 0) return true;
    return false;
}

} // namespace

int main() {
    setenv("MACKY_MSGBOX", "ok", 1); // never open an NSAlert from a test

    const auto installs = sims2::DetectInstalls();
    const sims2::Install* steam = nullptr;
    for (const auto& in : installs) {
        std::printf("[fuentes] %s: %s\n", sims2::SourceKindName(in.kind), in.game_root.c_str());
        if (in.exe_path.empty()) continue;
        const auto info = macky::sources::InspectExe(in.exe_path);
        const auto* known = info.ok ? sims2::FindKnownExe(info.sha256) : nullptr;
        std::printf("  exe %s\n  sha256=%s protection=%s base=0x%llx entry_section=%s known=%s\n", in.exe_path.c_str(),
                    info.sha256.c_str(), macky::sources::ProtectionName(info.protection),
                    static_cast<unsigned long long>(info.image_base), info.entry_section.c_str(), known ? known->label : "(desconocido)");
        if (in.kind == sims2::SourceKind::Steam && info.ok) {
            assert(info.protection == macky::sources::Protection::SteamStub);
            assert(info.image_base == kSteamBase && info.entry_section == ".bind");
            bool imports_steam_api = false;
            for (const auto& d : info.import_dlls) imports_steam_api |= (d == "steam_api.dll");
            assert(imports_steam_api);
            if (!steam) steam = &in;
        }
        if (in.kind == sims2::SourceKind::EaApp && info.ok) {
            assert(info.protection == macky::sources::Protection::OriginOoa);
            assert(info.import_dlls.size() == 1); // only Core/Activation.dll: OOA hides the real imports
        }
    }
    if (!steam) {
        std::puts("[steam_boot] sin copia de Steam (app 3314070): se omite el arranque");
        return 77;
    }

    macky::Win32Vfs::Instance().SetGameRoot(steam->game_root);
    macky::PeImage pe;
    assert(pe.LoadFromFile(steam->exe_path));
    assert(pe.ImageBase() == kSteamBase && pe.EntryPointVa() == kBindEntry);
    macky::X86HybridExecutor ex; // no SetCacheDirectory: decrypted code is never written anywhere
    ex.SetGuestModulePath(steam->guest_exe_path);
    assert(ex.LoadPe(pe, 0x70000000u));
    assert(ex.ImageBase() == kSteamBase);   // mapped at its preferred base, no relocation
    assert(ex.IsGuestRangeMapped(kBindEntry, 16));

    // What the stub asks the shell to open (Steam relaunch); answered like the shim does (33 = success).
    std::vector<std::string> shell_requests;
    ex.RegisterImportHandler("ShellExecuteA", [&shell_requests](macky::HybridCpuState& cpu, macky::X86HybridExecutor& e) -> bool {
        uint32_t a[6]{};
        for (auto& v : a) if (!e.Pop32(cpu, v)) return false;
        shell_requests.push_back((a[1] ? e.ReadGuestCString(a[1]) : std::string()) + " " + (a[2] ? e.ReadGuestCString(a[2]) : std::string()));
        cpu.regs[0] = 33u;
        return true;
    });

    const bool full = std::getenv("SIMS2_STEAM_BOOT_FULL") != nullptr;
    const auto r = ex.RunFromEntry(full ? 4000000000ull : kBoundedSteps);
    std::printf("[steam_boot] pasos=%llu halted=%d eip=0x%08x %s\n", static_cast<unsigned long long>(r.steps_executed),
                r.halted_cleanly, r.final_cpu.eip, r.error.c_str());
    assert(!r.decrypted_code_detected); // .text stays encrypted until Steam validates the license
    assert(GuestContains(ex, kDrmModule, kDrmModuleSize, "steamdrmp.dll"));
    assert(GuestContains(ex, kDrmModule, kDrmModuleSize, "_steam@12"));
    if (!full) {
        // Still inside the stub or its DRM module, with no error but the step budget.
        assert(!r.halted_cleanly);
        assert(r.error.find("Exceeded max hybrid execution steps") == 0);
        const uint32_t eip = r.final_cpu.eip;
        assert((eip >= kDrmModule && eip < kDrmModule + kDrmModuleSize) || (eip >= 0xa11e1000u && eip < 0xa120f000u));
    } else {
        assert(r.halted_cleanly); // TerminateProcess from the stub after asking Steam to relaunch
        assert(shell_requests.size() == 1 && shell_requests[0] == "open steam://run/3314070//");
    }
    std::puts("[steam_boot] OK");
    return 0;
}
