# Game sources: Steam, EA App and disc

Goal: anyone can play *The Sims 2* on a Mac with **their own legal copy** (Steam *Legacy Collection*, EA App *Ultimate Collection* or discs), without cracks and without our app replacing the store's license validation. Inventory taken on 2026-12-01 in read-only mode on the copies on this Mac (nothing was copied, nothing was launched: not the game, not Steam, not the EA App). There are no game bytes here: only paths, sizes, addresses and hashes.

Agreed order (`AGENTS.md`): first Steam, then EA, then disc.

**Esteban's decisions (2026-12-01):**

- **Yes:** "Preparing the game" may generate the native `.dylib` from the code that SteamStub decrypts in memory, **only on the user's Mac**: neither the decrypted bytes nor the `.dylib` leave it (not to the repo, not to the bundle, not to the shared cache, not to the diagnostics zip). The protection keeps running and validating with Steam on every launch: it is **not** skipped, not patched, and the license response is not emulated.
- **Discs:** after Steam and EA.

## 1. Inventory by source

### Hashes (SHA-256 of the whole file)

| File | Size | SHA-256 |
|---|---|---|
| Steam `EP9/TSBin/Sims2EP9.exe` | 18,662,696 | `24041f834e979cc088714713c3207540ff9093f51ff126450a4f7989432156b6` |
| Steam `EP9/TSBin/steam_api.dll` | 265,064 | `8d36de57cc6436f4e82ee672023f17a7f83a7a55af558582c2c139f83fb33ed0` |
| Steam `EP9/TSBin/crashpad_handler.exe` | 636,248 | `c750c5f545dc61adc5411cb08b964c6b64f18afaff82803436388b8688b95a6f` |
| Steam `EP9/TSBin/ijl15.dll` | 352,256 | `41d37bfb0a39017497e0aa373dc01f71ac9c5046c75f7cd269bee52112a5f3a1` |
| UC `Fun with Pets/SP9/TSBin/Sims2EP9.exe` | 17,316,712 | `c5b88af39a93d360e6b197368a64e06cd066fffbbff50c6a9797228174f9cb4d` |
| UC `…/TSBin/Core/Activation.dll` | 886,160 | `4824b79b12261b748de4c4e34f69a4c71dacfa877f1df19a938486ecf3aba5a7` |
| UC `…/TSBin/Core/Activation64.dll` | | `4527b3ca38c0010047252bb548fbb14e819374828d8fff12ce0bf52350647a1a` |
| UC `…/TSBin/Core/ActivationUI.exe` | | `214e21d567508777b5dbc7246e0237cf3046285d5bf900d8ea62c5bc23101d6f` |
| UC `…/TSBin/GDF.dll` | | `05997a8245383bcd94fd6e9920b784ea91698c4d6b137fda823ccd5252d9cd29` |
| Development `~/Downloads/rld-s2mg/Sims2EP9.exe` | 46,208,224 | `94ca5098cc5d715d883304e6850d4ab043c47cc4c142dbfa85f82edb37d44cb0` |

The table of known exes lives in code as metadata (`sims2::KnownExes()`, `src/sources.cpp`).

### Steam: *The Sims 2 Legacy Collection* (app 3314070)

- **Where:** the Mac Steam client lists it in `~/Library/Application Support/Steam/steamapps/libraryfolders.vdf` (library `/Volumes/Teban SSD/SteamLibrary`); `appmanifest_3314070.acf`: `installdir` = `The Sims 2 Legacy Collection`, `buildid` 18015495, depot 3314071, `StateFlags` 4. It was installed with the Mac client (runs with NotProton/CrossOver as a reference).
- **Layout:** `Base/`, `EP1`…`EP9/`, `SP1`, `SP2`, `SP4`…`SP7/` (only `TSData`), `Support/`, `install/VP6/`. A single executable: `EP9/TSBin/Sims2EP9.exe` (+ `steam_api.dll`, `crashpad_handler.exe`, `ijl15.dll`).
- **Exe:** PE32 i386 compiled 2025-04-07 (PDB `sims2remaster`), base `0xa0000000`, `SizeOfImage` `0x120f000`, Large Address Aware, `DYNAMIC_BASE` + `.reloc`, signed. Sections `.text .rdata .data LBMPEG_D .rsrc .reloc .bind`; entry `0xa11e1310` in `.bind`.
- **Protection: SteamStub 3.x x86.** The entry has the pattern of the 3.1 variant documented by Steamless (`call $+5; push eax..ebp; mov eax,[esp+1c]; sub eax,5; mov ecx,esp; and esp,-10h`). `.text` is encrypted on disk; the stub carries its DRM module encrypted (`steamdrmp.dll`, export `_steam@12`).
- **`steam_api.dll`:** PE32 base `0x3b400000`, 2024-06-18 (SDK with `SteamInternal_SteamAPI_Init`, ≥ 1.59). The exe imports 8 functions from it: `SteamAPI_RunCallbacks`, `SteamAPI_RegisterCallback`, `SteamAPI_UnregisterCallback`, `SteamInternal_ContextInit`, `SteamInternal_FindOrCreateUserInterface`, `SteamInternal_SteamAPI_Init`, `SteamAPI_Shutdown`, `SteamAPI_GetHSteamUser`. Interfaces it names: `SteamClient017/021`, `SteamUser023`, `SteamFriends017`, `SteamUtils010`, `STEAMAPPS_INTERFACE_VERSION008`, `SteamInput006`, `SteamController008`, matchmaking/networking. It looks for the client in `HKCU\Software\Valve\Steam\ActiveProcess` → `SteamClientDll` (`steamclient.dll`).
- **Same data as the UC?** `Base/TSData`: the same 1,332 files with the same size (only `Graphics Rules.sgr` changes, which Sikarugir patched in the UC copy) and identical hash in the samples (`objects.package`, `Sims07.package`, `ui.package`). **`EP9/TSData` is not the same** as the UC's `Fun with Pets/SP9/TSData`: 28 files change size (among them `ui.package` and `Materials.package`) and there is a new one (`Res/Config/SaveFileCriteria.xml`). Conclusion: the Legacy is the UC with the remaster's changes in EP9 and a new exe; **each copy runs with its own exe**, exes and data from different sources are not mixed.

**What the SteamStub does today in our emulator** (test `sims2_steam_boot` with `SIMS2_STEAM_BOOT_FULL=1`, headless, 1,709 M steps, ~35 s):

1. It loads at its preferred base `0xa0000000` without relocating (the memory window goes from `0x9fc00000` to the 4 GB top).
2. `GetModuleHandleA("kernel32.dll")` + `LoadLibraryA("msvcrt.dll")` + `calloc`/`free`/`vsprintf`; it decrypts `steamdrmp.dll` and maps it by hand at `0x10000000` (`VirtualAlloc 0x2d000`), resolving its ~95 imports from kernel32/advapi32/shell32 (reaches ~59.1 M steps).
3. `steamdrmp.dll`: `IsDebuggerPresent`, `NtSetInformationThread(…, 0x11 ThreadHideFromDebugger)`, reads its own whole exe (18.6 MB) and verifies it (~1,650 M steps of computation).
4. Its embedded `steam_api` looks up `HKCU\Software\Valve\Steam\ActiveProcess` (does not exist), `GetModuleHandleA("steamclient.dll")`, `OpenProcess`/`GetExitCodeProcess` of Steam's pid, prints `[S_API] SteamAPI_Init(): Could not determine Steam client install directory.`, looks for `steam_appid.txt` in the current directory, reads `HKLM\Software\Valve\Steam` and, with no client, does `ShellExecuteA("open", "steam://run/3314070//")` and `TerminateProcess(…, 0x35)`. That is the same thing Windows does without Steam open.

These were missing, and were added as families in `macky-core` (`52bda6f`): `msvcrt` `sprintf`/`vsprintf`/`_snprintf`/`_vsnprintf`/`*_s`/`_scprintf` (without `vsprintf` the stub falls into `int3` at `0xa11e33e2`), `FlushInstructionCache` (without it: `Application load error B:0000065559`), console (`WriteConsole*`, `ReadConsole*`, `GetConsole*CP`), `InterlockedFlushSList` and family, `ShellExecuteW` (launches nothing, answers `SE_ERR_NOASSOC` and logs it).

**What is missing to get through the stub with the real license** (in order):

1. **Guest `steamclient.dll` boundary** (decision in `macky-core/docs/steam-referentes.md` §0.1, now with new evidence): the DRM module does not use the `steam_api.dll` in the folder, it carries its own embedded one and loads `steamclient.dll` through the registry. So replacing only the 8 functions of `steam_api.dll` is not enough: we have to expose to the guest a `steamclient.dll` (exports `CreateInterface`, `Steam_BGetCallback`, `Steam_FreeLastCallback`, `Steam_GetAPICallResult`, …) with x86 `__thiscall` thunks into the Mac client's arm64 `steamclient.dylib` via `steam_bridge`. It serves both the DRM and the original `steam_api.dll`, which would run translated without changes.
2. **Guest PE DLL loader** in `X86HybridExecutor`: today `LoadLibrary` only returns handles for modules with shims; to run the real `steam_api.dll` (static import of the exe) we need to map a PE32 from disk, relocate it, resolve its imports and call `DllMain`. EA needs the same loader (`Activation.dll`).
3. **Registry and environment like `steam_helper`/`steam-shim`** (KB `steam/launch-integration`): `ActiveProcess\pid` (a pid that `OpenProcess`/`GetExitCodeProcess` see as alive), `ActiveProcess\SteamClientDll` → the guest path of our `steamclient.dll`, `SteamPath`, `HKLM\Software\Valve\Steam\InstallPath`, `SteamAppId=3314070`. Only the keys the disassembly shows being read.
4. **SteamStub handshake** if it shows up after the check: semaphores `STEAM_DIPC_CONSUME`/`SREAM_DIPC_PRODUCE` and event `STEAM_START_ACK_EVENT*` answered by a host thread, like Proton's `steam_drm_thread`. Not observed yet because the stub exits earlier.
5. **`GetModuleHandle` fidelity:** today `GetModuleHandleA("steamclient.dll")` returns `0x7e000000` (shared system base) even though it is not loaded, and `GetModuleFileNameW` of that handle gives the exe path. On Windows it would be `NULL`. The DRM asks at `0x100043e4`; fixing it may affect the UC/rld path, so it goes with its own test.
6. With all of the above the stub decrypts `.text` in memory and jumps to the OEP. **From there it is a different binary game:** the 2025 exe shares no addresses with the 2008 one; all the address-based findings in `AGENTS.md` and the `coverage-rld-s2mg` coverage map belong to the 2008 exe. The cache is already per exe SHA-256, so the Steam one starts its own map and its own seed.

**Legal/ethical:** it is the Proton model: the user's Steam client (open and signed in) validates that the account owns the app; we only translate calls. `steam_bridge` has no offline mode and no simulated ownership. `.text` is not decrypted outside the stub itself, no "unprotected" exe is saved and Steamless is not used. The local ARM64 cache (`.dylib`) from the `.text` decrypted in memory was confirmed by Esteban (above), only on the user's Mac.

**Effort:** high but reusable (points 1-3 are infrastructure that AoM and any Steam game also use). On the order of 2-3 large batches in `macky-core` + 1 in `sims2-mac` (coverage map of the 2025 exe).

### Steam: how it starts now (branch `steam-cliente`, 2026-12-01)

Measured headless and **without the real client** (`test_steam_boot`, Release, ~33-70 s), with the wiring the app uses (`sims2::PrepareSteamGuest`, `src/steam_guest.cpp`):

1. **Before the entry:** `steam_api.dll` (static import of the exe) is loaded as a real game DLL at its base `0x3b400000` (free below the 2025 exe) and its `DllMain` runs before the stub, like the Windows loader. `steamclient.dll` is registered at `C:\Program Files (x86)\Steam\steamclient.dll`, and `HKCU\Software\Valve\Steam\ActiveProcess` carries `pid` (that of `steam_osx` if Steam for Mac is open, otherwise 0) and `SteamClientDll`.
2. **Stub + DRM** (~1,709 M steps, same as before): the DRM reads `ActiveProcess` (`0x100046a7`, `0x1000456c`), checks the pid with `OpenProcess`/`GetExitCodeProcess` (answered by the real host process), does `LoadLibraryExW` on that path (`[S_API] SteamAPI_Init(): Loaded '...steamclient.dll' OK.`) and asks for `CreateInterface("SteamClient017")` and `("SteamClient014")`.
3. **Client verification** (`0x10002b60`, ~1,930 M more steps): `GetModuleHandleExA(FROM_ADDRESS, CreateInterface)` → `GetModuleFileNameW` → reads the whole `steamclient.dll` **file** (21.8 MB), verifies it and **compares the first `0x160` bytes of the in-memory PE header with the file's** (`0x10002c80..0x10002cd9`, with `ImageBase` normalized). Without the file: `Application load error 3:0000065434`; with a fabricated image: `3:0000065432`.
   **That is why** the bridge uses Valve's `steamclient.dll` that the user already has on this Mac (a Windows Steam in a bottle: here `/Volumes/Teban SSD/Bottles/Age of Mythology Retold/drive_c/Program Files (x86)/Steam/steamclient.dll`, SHA-256 `7388369f…590e`): it is mapped at its base `0x38000000` **without running any of its code**, and its 41 exports are redirected with `jmp rel32` to the bridge (the 13 we translate go to the native client; the rest, such as `Steam_LogOn`, stop the run by name). That is what NotProton does with the real `steamclient.dll` under Wine. The file is served read-only (`Win32Vfs::MapFile`) and is never copied or distributed.
4. **License** (the only thing that decides): `SteamClient014` `CreateSteamPipe` → `ConnectToGlobalUser` → `GetISteamUtils("SteamUtils007")` → `GetConnectedUniverse`, `GetAppID` → `GetISteamUser("SteamUser017")` → `GetISteamGenericInterface("STEAMAPPTICKET_INTERFACE_VERSION001")` → **`GetAppOwnershipTicketData(3314070, …)`**: the ownership ticket signed by Valve, which the DRM itself verifies. With the simulated client (signed in, **without** the app) there is no ticket: `Application load error 6:0000065432` and exit `0x36`. With Steam closed: `steam://run/3314070//` and exit, as on Windows.
5. On failure, the stub opens `Local\SteamStart_SharedMemLock` / `Local\SteamStart_SharedMemFile` (so Steam shows the error) and then the `MessageBox`. No `STEAM_DIPC_*` was seen: the `steam_helper` handshake is not needed so far.

**How far it gets today:** the start of the neighborhood chooser, see "Validation run". After the DRM decrypts `.text` and jumps to the OEP, the game's `steam_api.dll` does its `SteamAPI_Init` with `SteamClient021`/`SteamUser023`/`SteamUtils010`/`STEAMAPPS_INTERFACE_VERSION008` against the same module.

**What was implemented** (macky-core `steam-cliente`):

- **Game DLL loader** (`x86_guest_modules.cpp`, opt-in with `SetGameDllLoading`): mapping at the preferred base or relocated (`.reloc` HIGHLOW), imports (shims by name; another game DLL by name or ordinal; forwarders), implicit TLS + callbacks, `DllMain` through `CallGuest` (dependencies first), the exe's static imports before the entry (`BindStaticGameDlls`), `GetProcAddress` through the real export table, faithful `GetModuleFileName`/`GetModuleHandleEx(FROM_ADDRESS)`. Host modules (`RegisterHostModule`) with a real PE header and exports.
- **Faithful `GetModuleHandle`:** NULL + `ERROR_MOD_NOT_FOUND` for a module nobody loaded. In the development exe (rld, 49.6 M step probe) the only change is the CRT's `GetModuleHandleA("mscoree.dll")` (`0xe5cc72`), with the same result as before (there is no `CorExitProcess`). `OpenProcess(0)` fails as on Windows.
- **Guest `steamclient.dll`** (`steam_bridge/steamclient_x86.{hpp,cpp}`): cdecl exports (`CreateInterface`, `Steam_BGetCallback`, `Steam_FreeLastCallback`, `Steam_GetAPICallResult`, `Steam_IsKnownInterface`, `Steam_NotifyMissingInterface`, `Steam_ReleaseThreadLocalMemory`, no-op `Breakpad_*`) and per-version `__thiscall` thunks into the arm64 `steamclient.dylib`: `SteamClient021/017/014`, `SteamUser023` (and 0..2 of 017), `SteamUtils010` (and 0..18 of 007), `STEAMAPPS_INTERFACE_VERSION008`, `STEAMAPPTICKET_INTERFACE_VERSION001`. Indices taken from the disassembly of the flat API of the game's `steam_api.dll` (r2, read-only) and of the DRM itself. `CSteamID` through MSVC's hidden pointer, `SteamAPICall_t` in two words, callbacks copied to the guest heap, `SteamAppId`/`SteamGameId` into the host environment. A method without a translation **stops the run** with its name (`steamclient!SteamUtils010#14`) instead of inventing an answer.
- **Registry and pid:** `SeedGuestSteamRegistry` (only `pid` and `SteamClientDll`, what the DRM read) and `InstallSteamProcessProbe` (alive as long as `steam_osx` is alive).
- **Decrypted code for the AOT** (`macky/image_snapshot.hpp`): the first time the game's own code calls an import from a rewritten `.text`, the executor saves that `.text` to `~/Library/Application Support/MackyGames/TheSims2/decrypted/<sha256>.snap` (0600, folder 0700, with a per-range hash). `macky_recomp --image-snapshot` lays it over the exe before lifting. On load, a module whose hash only matches the snapshot stays **deferred**: it activates when the live `.text`, decrypted by the DRM in that same run, has the same hash. Without Steam validating there is no code and the module does not run.
- **sims2-mac:** `PrepareSteamGuest` (all of the above), coverage and module **per exe** (`coverage-<sha16>`, `sims2_native-<sha16>.dylib`; the development exe keeps `coverage-rld-s2mg` and `sims2_native.dylib`), "Preparing the game" with `--image-snapshot` and the decrypted hash (no snapshot yet: interpreter), data from the Steam copy itself when using its exe, and without the old `code_cache/cache_0x….bin` dump for that exe.

**Pending / risks:**

1. **Valve's `steamclient.dll` on the user's Mac.** Steam for Mac does not ship it. Today we look for it in bottles (CrossOver, Whisky, Sikarugir, `~/.wine`, `/Volumes/*/Bottles`). Without it the DRM stops at `3:0000065434`. Options for Esteban: (a) ask the user for a Windows Steam in a bottle (what is already here); (b) have our app download the Windows client package from Valve's CDN with the user's Steam. I would choose (a) for the first version and study (b) separately: (b) means downloading Valve binaries on our own and we need to read their terms first.
2. **The DRM's own module runs translated** (Esteban's decision, 2026-12-27; before, protection code was never lifted). `steamdrmp.dll` refuses the game with `S:0000065432` when its checks take more than 10 s, and the interpreter needed over 26 s for the decryption alone. The first launch translates the module from memory with the bundled `macky_recomp` (about 2.4 s) into `<state>/decrypted/mem-<hash>-<ABI>.dylib` (this user only, never in the repo, the bundle or the shared cache); later launches reuse it if the hash of the live code matches. It is the same code doing the same checks against Steam on every launch: nothing is skipped, patched or simulated. It needs the Command Line Tools; without them the DRM is interpreted and refuses the game.
3. Callbacks and `GetAPICallResult` copy the structs as they are (macOS pack 4 vs Windows pack 8): the conversion table by (id, size) from `steam-referentes.md` §0.3 is still missing.
4. Methods the game asks for that are not in the tables: the run stops with their name; they are added with evidence from the disassembly.

### Validation run with the user's Steam (done, 2026-12-27)

In the app, with the user's own Steam copy and an isolated home (`HOME` and `CFFIXED_USER_HOME`), M4 Pro:

- **License:** ownership ticket of 178 bytes, no `Application load error`, `.text decrypted by the protection in this run` and the snapshot saved.
- **Second launch, nothing passed by hand:** `prepare: reason=no-module build=yes`, the whole program translated in 152 s, `deferred native module on: 112225 functions (live .text matches its snapshot)`, first picture 4.9 s after that (57 s interpreted), 460 frames, EA logo video and loading screen whole at 1604x1008, the neighborhood chooser fading in behind the logo at the last picture, clean exit. All draws on the GPU, no fallback, no pipeline compiled while playing.
- **Not covered:** using the neighborhood chooser, playing a neighborhood or a lot, saves and sound of this copy.
- **Known gap:** the first launch has no snapshot yet, so it runs on the interpreter (under one frame per second at times); the translation happens at the second one.
- **Pipelines:** the list and the archives are shared by all versions of the game. A line is the draw state plus the hash of each shader's bytecode, and the archive key adds the hash of the translated shader, so a different shader is a different entry: nothing to separate by version.

Requirements: Steam for Mac open, signed in to the account that owns *The Sims 2 Legacy Collection*; `TheSims2.app` from the `steam-cliente` branch built and signed; the Windows Steam in the bottle intact (that is where `steamclient.dll` comes from).

```bash
cd /Users/eloboguerrero/GitHub/MackyGames/.worktrees/steam/sims2-mac
EXE="/Volumes/Teban SSD/SteamLibrary/steamapps/common/The Sims 2 Legacy Collection/EP9/TSBin/Sims2EP9.exe"
MACKY_TRACE_STEAM=1 MACKY_TRACE_MODULES=1 \
  build/TheSims2.app/Contents/MacOS/TheSims2 --exe "$EXE" > /tmp/sims2_steam.log 2>&1 &
```

What to look for in `/tmp/sims2_steam.log`, in order:

1. `[TheSims2] Steam: steam_api.dll cargada | steamclient.dll de Valve: … | Steam para Mac: abierto (pid N)`.
2. `[steamclient] CreateInterface(SteamClient017) -> ok` (if it says `native client not available`, the arm64 `steamclient.dylib` did not load: see `steam_bridge.hpp`).
3. `[steamclient] STEAMAPPTICKET_INTERFACE_VERSION001#0 GetAppOwnershipTicketData -> 3314070 -> N bytes` with N > 0. With 0: the account does not own the app or the Mac client does not provide that interface (`… -> STEAMAPPTICKET_INTERFACE_VERSION001 NULL`).
4. No `Steam Error: Application load error`; then `[x86] .text decrypted by the protection in this run: snapshot for the lifter at …/decrypted/24041f83….snap (this Mac only)`: the DRM accepted the license and the game runs.
5. Next expected boundary: the `SteamAPI_Init` of the game's `steam_api.dll` (`CreateInterface(SteamClient021)`, `Steam_IsKnownInterface`, interfaces through `GetISteamGenericInterface`). If it stops with `has no translation yet`, that name is the next method to translate.
6. The next launch builds `sims2_native-24041f834e979cc0.dylib` from the snapshot and activates it only when the DRM decrypts `.text` again (`[x86] deferred native module on: …`).

To repeat without waiting for the AOT: `--no-prepare`. To see every DRM import: `MACKY_TRACE_IMPORTS_FROM=1709000000`.

### EA App: *The Sims 2 Ultimate Collection*

- **Where:** the EA App only exists for Windows; here it is in a Wine bottle (`/Volumes/Teban SSD/Bottles/EA App/drive_c/Program Files/EA Games/The Sims 2 Ultimate Collection`). Layout per product: `Double Deluxe/{Base,EP2,SP4}`, `Fun with Pets/{EP4,SP1,SP9,Support}`, `University Life`, `Best of Business`, `Seasons`, `Bon Voyage`, `Free Time`, `Apartment Life`, `Glamour Life Stuff`, `__Installer`. It ships `CSBin/TS2BodyShop.exe` and `PackageInstaller.exe` (the Legacy does not).
- **Exe:** PE32 2008-10-11 (PDB `cm-sims2ep004`), base `0x400000`, sections `.text .rdata .data PIXO_RST PIXO_2D STLPORT_ LBMPEG_D .rsrc .ooa`; entry `0x14c8000` in `.ooa`; **a single import:** `Core/Activation.dll` ordinal 100. `.text` encrypted on disk.
- **`Activation.dll`:** PE32 2017-05-25, base `0x10000000`, signed by Electronic Arts, OpenSSL linked in, strings "EA DRM Helper", "No License", `Origin\Logs\`; imports `crypt32`, `wintrust`, `msvcp120`/`msvcr120`, `kernel32`, `user32`, `advapi32`, `shell32`, `shlwapi`. Next to it: `Activation64.dll`, `ActivationUI.exe` (Qt 4).
- **What it does at startup** (public knowledge about OOA, **to be confirmed in the disassembly**): `.ooa` calls `Activation.dll#100`, which asks the client (Origin/EA App) for a license tied to the account and the machine, caches it locally and uses it to decrypt `.text` in memory. Without a client or without a license it shows the activation error.
- **Useful fact:** the UC exe and the disc exe (`rld-s2mg`) have **the same compile date** (`Sat Oct 11 22:40:47 2008`) and the same data sections; the disc one is wrapped with SecuROM (`Stext … .securom`) and the UC one with `.ooa`. Hypothesis to verify: the UC's decrypted `.text` is the same code as the disc one, and then the coverage map and the `.dylib` we already have are reused by code hash (not file hash).
- **How others do it:** CrossOver/Wine runs the EA App inside the bottle and the game validates against it. I don't know of a legitimate method without the EA App.
- **What we are missing:** a PE DLL loader (the same as Steam's) for `Activation.dll` and its CRT (`msvcp120`/`msvcr120` from the vcredist shipped in `__Installer/vc`), `crypt32`/`wintrust` shims, and the channel to an EA App running in the user's bottle (if it is local TCP, it crosses from process to process with our WinSock shims; port and protocol **to be confirmed**).
- **Legal/ethical:** same as Steam if the license is validated by the user's EA App. Simulating the license response would be a crack: we don't do it.
- **Effort:** high and risky (undocumented EA protocol, changes with EA App versions). Comes after Steam.

### Discs (and their images)

- **No disc on this Mac:** no direct inventory. Public sources, **to be confirmed with each disc**: the base game and the first expansions use SafeDisc and the 2007-2008 ones SecuROM 7.x with a disc check. Windows 10 no longer loads the SafeDisc driver (`secdrv.sys`), so many discs do not start even on modern Windows.
- **Development exe `rld-s2mg`:** it is the disc exe of *Mansion & Garden Stuff* (SP9, 2008) with SecuROM sections (`Stext Sitext Srdata Sdata Sidata .securom`), base `0x400000`, paired with the UC's data. It is what runs today at ~60 FPS. **It is not a source for users**: it is marked in `KnownExes()` as "unsupported" and must not be offered in onboarding or in the shared cache.
- **What a disc would require:** SecuROM 7 reads the physical disc through SCSI pass-through (`DeviceIoControl`) and measures characteristics that an ISO does not preserve. Running it faithfully would require passing SCSI commands to a real optical drive on the Mac (IOKit). Very high effort; an ISO alone is not enough.
- **Realistic use of the disc:** a source of **data** (install `TSData` from the `.cab` files on the user's disc) plus an exe from a source that validates the license. Open decision for Esteban.

## 2. Detection and onboarding design

**Done in this stretch:**

- `macky-core` `macky/game_sources.hpp` (generic, no game data): Valve KeyValues, `SteamLibraries`/`FindSteamApp` (all the Mac client's libraries, including external drives), `FindBottleDriveCs`/`FindInBottles` (CrossOver, Whisky, Sikarugir/Wineskin, `~/.wine`, `/Volumes/*/Bottles`), `FindMountedVolumesWith` (mounted discs/images), `InspectExe` (SHA-256 + protection by sections). Read-only.
- `sims2-mac` `sims2/sources.hpp`: `DetectInstalls()` with app id 3314070, the UC paths inside `Program Files[ (x86)]/{EA,Origin} Games` and discs with an `autorun.inf` that names the game; `KnownExes()` by SHA-256. `main.cpp` no longer has paths from this Mac: `DetectUserGameRoot()` and `DetectExeCandidates()` use the detection (same order as before: `SIMS2_GAME_DIR`, EA, Steam).

**Proposed flow (Step 5 on the board):**

1. On open without `launch.cfg`: `DetectInstalls()` + `InspectExe` in the background (the exe's SHA-256 is computed once and saved with the choice).
2. A single supported source: used without asking. Several: a native picker with each copy ("Steam · Legacy Collection", "EA App · Ultimate Collection", "Disc" (*Disco*)), remembered in `~/Library/Application Support/MackyGames/TheSims2/launch.cfg` (`exe=`, `fuente=`). None: a screen that explains the three sources and lets you choose a folder.
3. Per source, before playing: Steam → Mac client open and signed in (if not, a message and an "Open Steam" (*Abrir Steam*) button; the stub's `steam://run` is never launched, since it would open the Windows version). EA → bottle with the EA App detected. Disc → today "not supported yet" (*no soportado todavía*) with the reason.
4. **"Preparing the game"** (branch `preparar-juego`) receives only `exe_sha256` + paths: it looks up seed/coverage by that hash (`data/exe_sha256.txt`, seed URL already by hash) and generates the `.dylib`. For Steam/EA the real code exists only after decryption in memory: preparation runs after the first validated launch (or with coverage captured in that run), not before. The shared cache already separates by exe; the development exe must never upload data as if it were a source.
5. Windows paths: `SetGuestModulePath` and `SeedSims2Registry` already distinguish the UC/Legacy layout (`Install::uc_layout`, `guest_exe_path`).

## 3. Plan in order

1. **(Done)** Generic detection + Sims 2 catalog + headless SteamStub boot test (`sims2_steam_boot`, `game_sources`).
2. **(Done, `steam-cliente`)** Guest PE32 DLL loader in `X86HybridExecutor` (map, relocate, imports, `DllMain`, `GetProcAddress` through the real export) with synthetic tests.
3. **(Done for what the DRM asks for, `steam-cliente`)** Guest `steamclient.dll` on `steam_bridge`: exports + `__thiscall` thunks generated for the interfaces that the DRM and `steam_api.dll` ask for (list above), callback conversion by (id, size).
4. **(Registry done, `steam-cliente`)** `steam_helper`-style registry/environment (`ActiveProcess\pid`, `SteamClientDll`); the `STEAM_DIPC_*` handshake did not show up.
5. **(Done, `steam-cliente`)** Faithful `GetModuleHandle` for unloaded modules (with a test showing the UC/rld stay the same).
6. Test in the app: Mac Steam open with the user's account → decrypted `.text` → OEP → new coverage of the 2025 exe → seed (see "Validation run"; snapshot + deferred module already ready).
7. Onboarding (Step 5) with a picker and per-source messages.
8. EA App: confirm in the disassembly of `Activation.dll` the channel to the EA App; reuse the DLL loader.
9. Discs: decide with Esteban (data from disc + exe from another source, or real SCSI pass-through).

## 4. How it was tested

- `steam-cliente` (macky-core + sims2-mac): `x86_guest_modules` (synthetic DLLs: relocation, imports by name/ordinal, TLS, `DllMain` order, `GetModuleHandle` NULL, host `steamclient.dll` and in Valve-image mode over a simulated client, registry + pid, snapshot) and `sims2_steam_boot` in three modes (`_full`: Steam closed → `steam://run`; `_sim`: account without the game → error 6 on the ticket). No test loads the real `steamclient.dylib` or writes a snapshot.

- `ctest` in the `fuentes-juego` worktree (macky-core `52bda6f` + sims2-mac): 40/40 green; `TheSims2.app` builds and passes `codesign --verify --deep --strict`.
- `test_game_sources` (macky-core): new/old VDF, appmanifest, bottles, volumes, `InspectExe` on synthetic PEs (SteamStub, OOA, SecuROM, SafeDisc, unprotected) and the msvcrt `printf` formatter.
- `test_steam_boot` (sims2-mac): detects the copies on the Mac, verifies protection/base/imports of each exe and runs 62 M steps of the real SteamStub (inside `steamdrmp.dll`, ~6 s). With `SIMS2_STEAM_BOOT_FULL=1` it runs the whole stub and checks `steam://run/3314070//` + exit. Without a Steam copy it returns 77 (skipped). It does not write a code cache or open dialogs.
