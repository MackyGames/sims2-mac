// Diagnostic probe (manual): the EA copy's own boot path up to its licence check, with no licence, no network
// and no child process. Runs on a throwaway copy (argv[1] = folder with TSBin/Sims2EP9.exe + TSBin/Core), so
// nothing of the user's install, bottle or account is read or written. It never answers "licensed".
#include "macky/pe_loader.hpp"
#include "macky/win32_system.hpp"
#include "macky/win32_vfs.hpp"
#include "macky/x86_hybrid.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>

static std::string Wide(macky::X86HybridExecutor& e, uint32_t va) {
    std::string out;
    for (uint32_t i = 0; va && i < 512; ++i) {
        uint16_t c = 0;
        if (!e.ReadGuestBytes(va + i * 2u, &c, 2) || !c) break;
        out.push_back(c < 0x80 ? static_cast<char>(c) : '?');
    }
    return out;
}

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    setenv("MACKY_MSGBOX", "ok", 1);
    const std::string root = argv[1];
    const uint64_t steps = argc > 2 ? std::strtoull(argv[2], nullptr, 10) : 200000000ull;
    auto& vfs = macky::Win32Vfs::Instance();
    vfs.SetGameRoot(root);
    vfs.SetDocumentsRoot(root + "/docs");
    vfs.SetOverrideRoot("");
    macky::Win32Registry::Instance().Clear();
    macky::PeImage pe;
    if (!pe.LoadFromFile(root + "/TSBin/Sims2EP9.exe")) { std::puts("[ea] no carga el exe"); return 1; }
    macky::X86HybridExecutor ex;
    ex.SetGuestModulePath("C:\\TSBin\\Sims2EP9.exe");
    if (!ex.LoadPe(pe, 0x70000000u)) { std::puts("[ea] LoadPe fallo"); return 1; }
    ex.SetGameDllLoading(true);
    std::string err;
    const bool bound = ex.BindStaticGameDlls(&err);
    std::printf("[ea] entry=0x%08x bind=%d %s\n", pe.EntryPointVa(), bound, err.c_str());
    if (const auto* m = ex.FindGuestModule("activation.dll"))
        std::printf("[ea] activation base=0x%08x entry=0x%08x ord100=0x%08x\n", m->base, m->entry, m->ordinals.count(100) ? m->ordinals.at(100) : 0);
    auto log = [&ex](const char* fn, int arg, bool wide) {
        auto prev = ex.ImportHandlerFor(fn);
        if (!prev) { std::printf("[ea] sin shim: %s\n", fn); return; }
        const std::string name = fn;
        ex.RegisterImportHandler(fn, [prev, name, arg, wide](macky::HybridCpuState& c, macky::X86HybridExecutor& e) -> bool {
            uint32_t va = 0;
            e.ReadGuestU32(c.regs[4] + 4u * arg, va);
            std::printf("[ea] pide %s '%s'\n", name.c_str(), va > 0xffff ? (wide ? Wide(e, va) : e.ReadGuestCString(va, 256)).c_str() : std::to_string(va).c_str());
            std::fflush(stdout);
            return prev(c, e);
        });
    };
    // Arguments: the return address is already popped when a handler runs; index 0 is the first one.
    for (auto f : {"CreateFileW", "LoadLibraryW", "LoadLibraryExW", "GetModuleHandleW", "GetEnvironmentVariableW", "OpenMutexW", "FindFirstFileW", "PathFileExistsW", "GetFileAttributesW"}) log(f, 0, true);
    for (auto f : {"CreateFileA", "LoadLibraryA", "LoadLibraryExA", "GetModuleHandleA", "GetEnvironmentVariableA", "getenv", "PathFileExistsA", "GetVolumeInformationA", "gethostbyname"}) log(f, 0, false);
    log("GetProcAddress", 1, false);
    for (auto f : {"RegOpenKeyExW", "RegQueryValueExW"}) log(f, 1, true);
    for (auto f : {"RegOpenKeyExA", "RegQueryValueExA", "MessageBoxA"}) log(f, 1, false);
    log("CreateMutexA", 2, false);
    log("CreateFileMappingA", 5, false);
    log("CreateEventW", 3, true);
    log("MessageBoxW", 1, true);
    auto block = [&ex](const char* fn, int nargs, int text_arg, bool wide, uint32_t result) {
        const std::string name = fn;
        ex.RegisterImportHandler(fn, [name, nargs, text_arg, wide, result](macky::HybridCpuState& c, macky::X86HybridExecutor& e) -> bool {
            uint32_t a[16]{};
            for (int i = 0; i < nargs; ++i) if (!e.Pop32(c, a[i])) return false;
            std::printf("[ea] BLOQUEADO %s '%s'\n", name.c_str(), a[text_arg] > 0xffff ? (wide ? Wide(e, a[text_arg]) : e.ReadGuestCString(a[text_arg], 256)).c_str() : "");
            macky::SetLastError(2);
            c.regs[0] = result;
            return true;
        });
    };
    // The unlicensed block the DLL hands to its helper; MACKY_EA_BLOCK=<file> saves it (no account data exists here).
    static uint32_t s_section = 0, s_size = 0, s_view = 0;
    if (auto prev = ex.ImportHandlerFor("CreateFileMappingA"))
        ex.RegisterImportHandler("CreateFileMappingA", [prev](macky::HybridCpuState& c, macky::X86HybridExecutor& e) -> bool {
            uint32_t size = 0;
            e.ReadGuestU32(c.regs[4] + 16u, size);
            const bool ok = prev(c, e);
            s_section = c.regs[0]; s_size = size;
            std::printf("[ea] seccion 0x%x de %u bytes\n", s_section, s_size);
            return ok;
        });
    if (auto prev = ex.ImportHandlerFor("MapViewOfFile"))
        ex.RegisterImportHandler("MapViewOfFile", [prev](macky::HybridCpuState& c, macky::X86HybridExecutor& e) -> bool {
            uint32_t h = 0;
            e.ReadGuestU32(c.regs[4], h);
            const bool ok = prev(c, e);
            if (h == s_section) s_view = c.regs[0];
            return ok;
        });
    ex.RegisterImportHandler("CreateProcessW", [](macky::HybridCpuState& c, macky::X86HybridExecutor& e) -> bool {
        uint32_t a[10]{};
        for (auto& v : a) if (!e.Pop32(c, v)) return false;
        std::printf("[ea] BLOQUEADO CreateProcessW app='%s' linea='%s' hereda=%u flags=0x%x env=%d dir='%s'\n", Wide(e, a[0]).c_str(), Wide(e, a[1]).c_str(), a[4], a[5], a[6] != 0, Wide(e, a[7]).c_str());
        for (uint32_t p = a[6], i = 0; p && i < 400; ++i) { // names only: values may be personal
            std::string v = Wide(e, p);
            if (v.empty()) break;
            std::printf("[ea]   env %s\n", v.substr(0, v.find('=', 1)).c_str());
            p += 2u * static_cast<uint32_t>(v.size() + 1);
        }
        if (const char* out = std::getenv("MACKY_EA_BLOCK"); out && s_view && s_size && s_size <= 1u << 20) {
            std::string bytes(s_size, '\0');
            if (e.ReadGuestBytes(s_view, bytes.data(), s_size))
                if (std::FILE* f = std::fopen(out, "wb")) { std::fwrite(bytes.data(), 1, bytes.size(), f); std::fclose(f); }
        }
        macky::SetLastError(2);
        c.regs[0] = 0;
        return true;
    });
    block("CreateProcessA", 10, 0, false, 0);
    block("CreateProcessAsUserW", 11, 1, true, 0);
    block("ShellExecuteA", 6, 2, false, 2);
    block("ShellExecuteW", 6, 2, true, 2);
    block("ShellExecuteExW", 1, 0, true, 0);
    block("socket", 3, 0, false, 0xffffffffu);
    // Functions without a shim yet: logged, and answered with "failed / nothing there" (never with success
    // for anything that checks signatures, processes or a licence).
    block("DisableThreadLibraryCalls", 1, 0, false, 1);
    block("AttachThreadInput", 3, 0, false, 0);
    block("BringWindowToTop", 1, 0, false, 0);
    block("ConvertStringSidToSidW", 2, 0, true, 0);
    block("CryptMsgGetParam", 5, 0, false, 0);
    block("CryptQueryObject", 11, 1, true, 0);
    block("WinVerifyTrust", 3, 0, false, 0x800B0100u); // TRUST_E_NOSIGNATURE
    block("DeregisterEventSource", 1, 0, false, 0);
    block("RegisterEventSourceA", 2, 1, false, 0);
    block("ReportEventA", 9, 0, false, 0);
    block("EnumWindows", 2, 0, false, 1); // no windows
    block("GetProcessWindowStation", 0, 0, false, 0);
    block("GetUserObjectInformationW", 5, 0, false, 0);
    block("OpenMutexA", 3, 2, false, 0);
    block("PathFileExistsA", 1, 0, false, 0);
    block("PostMessageW", 4, 0, false, 0);
    block("SaferCreateLevel", 5, 0, false, 0);
    block("SaferCloseLevel", 1, 0, false, 0);
    block("SaferComputeTokenFromLevel", 5, 0, false, 0);
    block("SetTokenInformation", 4, 0, false, 0);
    block("SetErrorMode", 1, 0, false, 0);
    block("SetEnvironmentVariableW", 2, 0, true, 1);
    ex.RegisterImportHandler("SystemTimeToTzSpecificLocalTime", [](macky::HybridCpuState& c, macky::X86HybridExecutor& e) -> bool {
        uint32_t a[3]{};
        for (auto& v : a) if (!e.Pop32(c, v)) return false;
        uint8_t st[16]{};
        c.regs[0] = e.ReadGuestBytes(a[1], st, 16) && e.WriteGuestBytes(a[2], st, 16) ? 1u : 0u; // probe runs in UTC
        return true;
    });
    const auto r = ex.RunFromEntry(steps);
    std::printf("[ea] pasos=%llu fin=%d eip=0x%08x %s\n", static_cast<unsigned long long>(r.steps_executed), r.halted_cleanly, r.final_cpu.eip, r.error.c_str());
    if (const auto* m = ex.GuestModuleAt(r.final_cpu.eip)) std::printf("[ea] dentro de %s+0x%x\n", m->name.c_str(), r.final_cpu.eip - m->base);
    return 0;
}
