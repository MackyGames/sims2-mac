// Sources of the user's copy, and the Steam copy's own boot path, without a window.
//
// 1. DetectInstalls() + InspectExe on whatever this Mac has (prints it; nothing is required).
// 2. If the Steam Legacy Collection is installed (app 3314070 in any Steam library), loads its real
//    Sims2EP9.exe at its preferred base 0xa0000000 with the app's own Steam wiring (sims2::PrepareSteamGuest:
//    steam_api.dll as a real guest DLL, Valve's steamclient.dll from this Mac's bottles with its exports
//    detoured to the bridge, ActiveProcess in the registry) and runs the SteamStub 3.1 entry (.bind,
//    0xa11e1310) under the interpreter. The native steamclient.dylib is never loaded: the client table is a
//    stand-in that either fails (Steam closed) or is a simulated account that does NOT own the game.
//    Nothing is written: no snapshot, no code cache, no dialogs (MACKY_MSGBOX=ok); the exe is only read.
//    - default: 62 M steps, until the DRM module (steamdrmp.dll, export _steam@12) runs at 0x10000000.
//    - SIMS2_STEAM_BOOT_FULL=1: the whole stub with Steam closed (pid 0): steam://run/3314070// and exit.
//    - SIMS2_STEAM_CLIENT_SIM=1: Steam open, account without the game: the DRM asks SteamClient014 /
//      SteamUtils007 / STEAMAPPTICKET_INTERFACE_VERSION001 for the ownership ticket and refuses (error 6).
// Without a Steam copy the boot part is skipped (exit 77, ctest SKIP_RETURN_CODE).
#include "sims2/sources.hpp"
#include "sims2/steam_guest.hpp"

#include "macky/pe_loader.hpp"
#include "macky/steam_bridge/steamclient_x86.hpp"
#include "macky/win32_system.hpp"
#include "macky/win32_vfs.hpp"
#include "macky/x86_hybrid.hpp"

#include <unistd.h>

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

// ---- Simulated Steam client (honest): Steam open and logged on, but the account does NOT own app
// 3314070. Only for this test: it shows how far the DRM goes and which interfaces it asks for, and it
// must end refused. Nothing here ever answers "owned".
struct FakeIface { void** vt; };
std::vector<std::string> g_fake_requests;
void* g_client_vt[64];
void* g_user_vt[64];
void* g_utils_vt[64];
void* g_apps_vt[64];
void* g_ticket_vt[64];
FakeIface g_client{g_client_vt}, g_user{g_user_vt}, g_utils{g_utils_vt}, g_apps{g_apps_vt}, g_ticket{g_ticket_vt};

void* FakeIfaceFor(const char* ver) {
    const std::string v = ver ? ver : "";
    g_fake_requests.push_back(v);
    if (v.rfind("SteamClient", 0) == 0) return &g_client;
    if (v.rfind("SteamUser", 0) == 0) return &g_user;
    if (v.rfind("SteamUtils", 0) == 0) return &g_utils;
    if (v.rfind("STEAMAPPS_INTERFACE_VERSION", 0) == 0) return &g_apps;
    if (v.rfind("STEAMAPPTICKET_INTERFACE_VERSION", 0) == 0) return &g_ticket;
    return nullptr;
}

void InitFakeClient() {
    g_client_vt[0] = reinterpret_cast<void*>(+[](void*) -> int32_t { return 1; });            // CreateSteamPipe
    g_client_vt[1] = reinterpret_cast<void*>(+[](void*, int32_t) -> bool { return true; });   // BReleaseSteamPipe
    g_client_vt[2] = reinterpret_cast<void*>(+[](void*, int32_t) -> int32_t { return 1; });   // ConnectToGlobalUser
    g_client_vt[4] = reinterpret_cast<void*>(+[](void*, int32_t, int32_t) {});                // ReleaseUser
    for (int i : {5, 8, 12, 15})                                                               // GetISteam{User,Friends,Generic,Apps}
        g_client_vt[i] = reinterpret_cast<void*>(+[](void*, int32_t, int32_t, const char* v) -> void* { return FakeIfaceFor(v); });
    g_client_vt[9] = reinterpret_cast<void*>(+[](void*, int32_t, const char* v) -> void* { return FakeIfaceFor(v); });
    g_client_vt[23] = reinterpret_cast<void*>(+[](void*) -> bool { return true; });
    g_user_vt[0] = reinterpret_cast<void*>(+[](void*) -> int32_t { return 1; });
    g_user_vt[1] = reinterpret_cast<void*>(+[](void*) -> bool { return true; });               // BLoggedOn
    g_user_vt[2] = reinterpret_cast<void*>(+[](void*) -> uint64_t { return 0x0110000100000001ull; });
    g_user_vt[18] = reinterpret_cast<void*>(+[](void*, uint64_t, uint32_t) -> int32_t { return 1; }); // k_EUserHasLicenseResultDoesNotHaveLicense
    g_utils_vt[9] = reinterpret_cast<void*>(+[](void*) -> uint32_t { return sims2::kSteamAppId; });
    g_utils_vt[2] = reinterpret_cast<void*>(+[](void*) -> int32_t { return 1; });             // k_EUniversePublic
    g_utils_vt[3] = reinterpret_cast<void*>(+[](void*) -> uint32_t { return 1764633600u; });
    for (int i : {0, 1, 2, 3, 9, 27}) g_apps_vt[i] = reinterpret_cast<void*>(+[](void*) -> bool { return false; }); // not subscribed
    g_apps_vt[6] = reinterpret_cast<void*>(+[](void*, uint32_t) -> bool { return false; });  // BIsSubscribedApp: no
    g_apps_vt[19] = reinterpret_cast<void*>(+[](void*, uint32_t) -> bool { return true; });  // installed on disk
    // GetAppOwnershipTicketData: no ticket, because this account does not own the app.
    g_ticket_vt[0] = reinterpret_cast<void*>(+[](void*, uint32_t, void*, uint32_t, uint32_t*, uint32_t*, uint32_t*, uint32_t*) -> uint32_t { return 0; });
}

} // namespace

int main() {
    assert(sims2::SteamErrorCode("Application load error 6:0000065432") == "6:0000065432");
    assert(sims2::SteamErrorCode("no code") == "no code");
    assert(sims2::SteamAccountLacksGame("6:0000065432") && !sims2::SteamAccountLacksGame("S:0000065432"));
    setenv("MACKY_MSGBOX", "ok", 1); // never open an NSAlert from a test

    const auto installs = sims2::DetectInstalls();
    const sims2::Install* steam = nullptr;
    for (const auto& in : installs) {
        std::printf("[sources] %s: %s\n", sims2::SourceKindName(in.kind), in.game_root.c_str());
        if (in.exe_path.empty()) continue;
        const auto info = macky::sources::InspectExe(in.exe_path);
        const auto* known = info.ok ? sims2::FindKnownExe(info.sha256) : nullptr;
        std::printf("  exe %s\n  sha256=%s protection=%s base=0x%llx entry_section=%s known=%s\n", in.exe_path.c_str(),
                    info.sha256.c_str(), macky::sources::ProtectionName(info.protection),
                    static_cast<unsigned long long>(info.image_base), info.entry_section.c_str(), known ? known->label : "(unknown)");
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
        std::puts("[steam_boot] no Steam copy (app 3314070): skipping the boot");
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

    // The app's own wiring (sims2::PrepareSteamGuest): the game's steam_api.dll as a real guest DLL,
    // steamclient.dll (Valve's file when this Mac has one, mapped without running it) over a client table,
    // and the registry + Steam pid the DRM looks for. The native steamclient.dylib is never loaded here:
    //  - default / SIMS2_STEAM_BOOT_FULL=1: Steam is closed (pid 0) and the client table only fails.
    //  - SIMS2_STEAM_CLIENT_SIM=1: Steam "open" (this test's own pid) with a simulated client that is
    //    logged on but does NOT own app 3314070. Nothing here ever answers "owned".
    const bool sim = std::getenv("SIMS2_STEAM_CLIENT_SIM") != nullptr;
    const bool full = sim || std::getenv("SIMS2_STEAM_BOOT_FULL") != nullptr;
    std::vector<std::string> kernel_objects, message_boxes;
    macky::steam_bridge::ClientLibrary client{};
    if (sim) {
        InitFakeClient();
        client.create_interface = [](const char* v, int32_t* rc) -> void* { void* p = FakeIfaceFor(v); if (rc) *rc = p ? 0 : 1; return p; };
    } else {
        client.create_interface = [](const char* v, int32_t* rc) -> void* { g_fake_requests.push_back(v ? v : ""); if (rc) *rc = 1; return nullptr; };
    }
    client.get_callback = [](int32_t, macky::steam_bridge::CallbackMsg*) -> bool { return false; };
    client.free_last_callback = [](int32_t) {};
    client.get_api_call_result = [](int32_t, uint64_t, void*, int32_t, int32_t, bool* f) -> bool { if (f) *f = true; return false; };
    macky::Win32Registry::Instance().Clear();
    sims2::SteamGuestSetup setup; // no state_dir: no snapshot is ever written by a test
    setup.injected_library = &client;
    setup.steam_pid = sim ? static_cast<int64_t>(getpid()) : 0;
    if (const char* dll = std::getenv("SIMS2_STEAMCLIENT_DLL")) setup.steamclient_dll = dll;
    const sims2::SteamGuestReport report = sims2::PrepareSteamGuest(ex, setup);
    std::printf("[steam_boot] %s\n", report.note.c_str());
    assert(report.steam_api_loaded && report.snapshot.empty());
    const auto* api = ex.FindGuestModule("steam_api.dll");
    assert(api && api->base == 0x3b400000u && api->entry != 0); // its preferred base is free under the 2025 exe
    assert(ex.HasPendingDllInits());                            // DllMain runs before the stub, like Windows' loader
    const auto* sc = ex.FindGuestModule("steamclient.dll");
    assert(sc && sc->guest_path == "C:\\Program Files (x86)\\Steam\\steamclient.dll");
    const bool valve_client = !report.steamclient_dll.empty();
    if (valve_client) assert(sc->base == 0x38000000u && !sc->host); // Valve's image at its own base
    // Named kernel objects the stub opens (its handshake with the Steam client), and the stub's error box.
    for (const char* fn : {"OpenEventA", "OpenFileMappingA", "OpenSemaphoreA", "CreateSemaphoreA", "OpenMutexA"}) {
        auto prev = ex.ImportHandlerFor(fn);
        if (!prev) continue;
        const std::string name = fn;
        const uint32_t name_arg = (name.rfind("Open", 0) == 0) ? 2u : 3u;
        ex.RegisterImportHandler(fn, [prev, name, name_arg, &kernel_objects](macky::HybridCpuState& cpu, macky::X86HybridExecutor& e) -> bool {
            uint32_t va = 0;
            e.ReadGuestU32(cpu.regs[4] + 4u * name_arg, va);
            kernel_objects.push_back(name + " '" + (va ? e.ReadGuestCString(va, 128) : std::string("(null)")) + "'");
            return prev(cpu, e);
        });
    }
    if (auto prev = ex.ImportHandlerFor("MessageBoxA")) {
        ex.RegisterImportHandler("MessageBoxA", [prev, &message_boxes](macky::HybridCpuState& cpu, macky::X86HybridExecutor& e) -> bool {
            uint32_t text = 0;
            e.ReadGuestU32(cpu.regs[4] + 4u, text);
            message_boxes.push_back(text ? e.ReadGuestCString(text, 256) : std::string());
            return prev(cpu, e);
        });
    }

    // What the stub asks the shell to open (Steam relaunch); answered like the shim does (33 = success).
    std::vector<std::string> shell_requests;
    ex.RegisterImportHandler("ShellExecuteA", [&shell_requests](macky::HybridCpuState& cpu, macky::X86HybridExecutor& e) -> bool {
        uint32_t a[6]{};
        for (auto& v : a) if (!e.Pop32(cpu, v)) return false;
        shell_requests.push_back((a[1] ? e.ReadGuestCString(a[1]) : std::string()) + " " + (a[2] ? e.ReadGuestCString(a[2]) : std::string()));
        cpu.regs[0] = 33u;
        return true;
    });

    const auto r = ex.RunFromEntry(full ? 8000000000ull : kBoundedSteps);
    std::printf("[steam_boot] steps=%llu halted=%d eip=0x%08x %s\n", static_cast<unsigned long long>(r.steps_executed),
                r.halted_cleanly, r.final_cpu.eip, r.error.c_str());
    if (const char* dump = std::getenv("SIMS2_DUMP_VA")) { // diagnosis: "va:len" of guest memory as hex (stdout only)
        const uint32_t va = static_cast<uint32_t>(std::strtoul(dump, nullptr, 0));
        const char* colon = std::strchr(dump, ':');
        const uint32_t len = colon ? static_cast<uint32_t>(std::strtoul(colon + 1, nullptr, 0)) : 64u;
        std::vector<uint8_t> b(len);
        if (ex.ReadGuestBytes(va, b.data(), len)) {
            std::printf("[dump 0x%08x] ", va);
            for (uint8_t x : b) std::printf("%02x", x);
            std::printf("\n");
        }
    }
    const auto& log = macky::steam_bridge::GuestSteamClientTrace();
    for (const auto& i : log.interfaces) std::printf("[steam_boot] interface %s\n", i.c_str());
    for (const auto& c : log.calls) std::printf("[steam_boot] call %s\n", c.c_str());
    if (!log.untranslated.empty()) std::printf("[steam_boot] untranslated: %s\n", log.untranslated.c_str());
    for (const auto& q : shell_requests) std::printf("[steam_boot] shell %s\n", q.c_str());
    for (const auto& o : kernel_objects) std::printf("[steam_boot] object %s\n", o.c_str());
    for (const auto& m : message_boxes) std::printf("[steam_boot] message %s\n", m.c_str());

    assert(!r.decrypted_code_detected); // .text stays encrypted: no client here owns the game
    assert(!ex.DecryptedCodeReached());
    assert(!ex.HasPendingDllInits());   // steam_api.dll's DllMain ran
    assert(GuestContains(ex, kDrmModule, kDrmModuleSize, "steamdrmp.dll"));
    assert(GuestContains(ex, kDrmModule, kDrmModuleSize, "_steam@12"));
    if (!full) {
        // Still inside the stub or its DRM module, with no error but the step budget.
        assert(!r.halted_cleanly);
        assert(r.error.find("Exceeded max hybrid execution steps") == 0);
        const uint32_t eip = r.final_cpu.eip;
        assert((eip >= kDrmModule && eip < kDrmModule + kDrmModuleSize) || (eip >= 0xa11e1000u && eip < 0xa120f000u));
    } else if (!sim) {
        // Steam closed (ActiveProcess\pid = 0): the DRM asks Steam to relaunch the game and quits, as on Windows.
        assert(r.halted_cleanly);
        assert(shell_requests.size() == 1 && shell_requests[0] == "open steam://run/3314070//");
        // It still loads steamclient.dll (SteamClientDll is there) and asks for SteamClient017 and 014; with no
        // client behind them both come back NULL and no interface ever reaches the guest.
        assert(g_fake_requests.size() == 2 && log.interfaces.empty());
    } else {
        // Steam open, account without the game: the DRM finds steamclient.dll through ActiveProcess, checks
        // Valve's file, connects (SteamClient014 pipe + global user), asks SteamUtils007 for the universe and
        // the app id, and asks STEAMAPPTICKET_INTERFACE_VERSION001 for the ownership ticket of 3314070. No
        // ticket: "Application load error 6:0000065432" and exit 0x36. Without Valve's file on this Mac it
        // stops earlier, when it cannot open the steamclient.dll it loaded (3:0000065434).
        assert(r.halted_cleanly && shell_requests.empty());
        assert(message_boxes.size() == 1);
        if (valve_client) {
            assert(message_boxes[0] == "Application load error 6:0000065432");
            bool ticket = false, client014 = false;
            for (const auto& c : log.calls) {
                ticket |= c.find("STEAMAPPTICKET_INTERFACE_VERSION001#0 GetAppOwnershipTicketData -> 3314070 -> 0 bytes") == 0;
                client014 |= c.find("SteamClient014#2 ConnectToGlobalUser") == 0;
            }
            assert(ticket && client014 && log.untranslated.empty());
        } else {
            assert(message_boxes[0] == "Application load error 3:0000065434");
        }
    }
    std::puts("[steam_boot] OK");
    return 0;
}
