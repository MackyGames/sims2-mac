# Analysis of the original: The Sims 2 (sims2-mac)

Read-only analysis of the user's copies:
- **Main (EA):** *The Sims 2 Ultimate Collection* (`/Volumes/Teban SSD/Bottles/EA App/drive_c/Program Files/EA Games/The Sims 2 Ultimate Collection/Fun with Pets/SP9/TSBin/Sims2EP9.exe`)
- **Clean executable base (Steam):** *The Sims 2 Legacy Collection* (`/Volumes/Teban SSD/SteamLibrary/steamapps/common/The Sims 2 Legacy Collection/EP9/TSBin/Sims2EP9.exe`, 18,662,696 bytes, compiled `Mon Apr 7 18:39:58 2025`, no third-party patches)

---

## 1. Identity

| Field | Value | Evidence |
|---|---|---|
| Game and edition | *The Sims 2: Ultimate Collection* (base + all expansions and packs up to *Mansion & Garden Stuff* / SP9) | EA install folder (`Double Deluxe`, `University Life`, `Best of Business`, `Seasons`, `Bon Voyage`, `Free Time`, `Apartment Life`, `Fun with Pets/SP9`) |
| Store and version | EA App / Origin (compiled `Sat Oct 11 22:40:47 2008`, PDB `cm-sims2ep004`); Steam *Legacy Collection* reference (compiled `Mon Apr 7 18:52:50 2025`, PDB `sims2remaster`) | `rabin2 -I` on both `Sims2EP9.exe` |
| Main executable(s) | `Fun with Pets/SP9/TSBin/Sims2EP9.exe` (17,316,712 bytes) | `ls -la` and `rabin2 -I` |
| Architecture (x86 / x64) | x86 (PE32, 32-bit, i386) | `file` and `rabin2 -I` (`class PE32`, `bits 32`, `machine i386`) |
| Engine | Maxis's proprietary engine (*The Sims 2 Engine*) with D3DX9 and Pixomatic (`PIXO_RST`, `PIXO_2D` in EA 2008) | `rabin2 -S` and `rabin2 -z` |

## 2. CPU (for static recompilation)

| Field | Value | Evidence |
|---|---|---|
| Architecture and instruction set | 32-bit x86 with heavy use of **x87** (`fadds`, `fmull`, `fdivl`, `fstpt`, `fldcw`, `fldt`) | `objdump -d --start-address=0x401000 --stop-address=0x420000 Sims2EP9.exe` (EA) |
| Tables that help discover the code | Relocations present in EA (`relocs: true`), base `0x400000`, `.text` 14.5 MB (`0xdd2000`). Steam has `.reloc` (`0xe6200`) and base `0xa0000000` | `rabin2 -I` and `rabin2 -S` |
| Hard indirect jumps | Unconfirmed (control-flow analysis of `.text` pending) | Full disassembly pending |
| Code generated at runtime | Unconfirmed (the game uses scripts/Lua in Legacy and SimAntics in `.package`, no native JIT observed) | `EP9/TSBin/lua` in Legacy; confirmation in `.text` pending |
| Executable protection or packing | **EA (2008):** `.ooa` section (Origin Online Activation) + single static import `core/activation.dll`. `.rdata` is not encrypted. **Steam (2025):** no `.ooa`, imports exposed | `rabin2 -S` and `rabin2 -l` |
| Threads and shared memory | Uses Win32 synchronization (`CreateEventW`, `WaitForMultipleObjects`, `LockFileEx`), multithreading to be confirmed | `rabin2 -i` on `Sims2EP9.exe` (Steam) |
| Result of the first static test | `PeImage` (`analyze_pe`) read 7 sections and 407 imports across 14 DLLs of the clean `Sims2EP9.exe` (Steam). Running `lift_probe` and `objdump -d` at the start of `.text` (`0x401000` in EA and `0xa0001000` in Steam), both copies have **`.text` encrypted on disk** (only 1 random match of `55 8B EC` in 14 MB, with invalid/random bytes such as `aas`, `sahf`, `<unknown>`) | `macky-core/build/lift_probe` and `objdump -d` on the EA and Steam `Sims2EP9.exe` |
| Chosen path (static / hybrid) and why | **Hybrid** (justified per `macky-core/PLAN.md`): both `.ooa` (EA) and `.bind` (SteamStub) encrypt `.text` on disk and decrypt it in memory at startup (`EntryPointVA: 0xa11e1310` in `.bind`). It has to run/decrypt at startup the first time and save the translated ARM64 code to disk for later static execution | Direct evidence in the `.text` of both copies |

## 3. DLLs it imports

Table based on the static imports of `Sims2EP9.exe` (Steam Legacy Collection, without `.ooa`) and the DLLs present in both installs.

| DLL | From whom | What for | Functions or interfaces it uses |
|---|---|---|---|
| `d3d9.dll` | Windows (DirectX 9) | 3D rendering | `Direct3DCreate9` (and D3DX9 statically linked with `ID3DXFragmentLinker`) |
| `dsound.dll` | Windows (DirectSound) | 3D audio and mixing | `DirectSoundCreate` |
| `winmm.dll` | Windows | Timers and multimedia reading | `timeGetTime`, `timeBeginPeriod`, `timeEndPeriod`, `mmioOpenA`, `mmioRead`, `mmioSeek`, `mmioDescend`, `mmioAscend`, `mmioGetInfo`, `mmioSetInfo`, `mmioAdvance`, `mmioClose` |
| `avifil32.dll` | Windows | AVI video recording/reading | `AVIFileInit`, `AVIFileExit`, `AVIFileOpenA`, `AVIFileCreateStreamA`, `AVIStreamSetFormat`, `AVIStreamWrite`, `AVIStreamRelease`, `AVIFileRelease` |
| `msvfw32.dll` | Windows (Video for Windows) | Video compression/decompression | `ICOpen`, `ICClose`, `ICGetInfo`, `ICSendMessage`, `ICSeqCompressFrameStart`, `ICSeqCompressFrame`, `ICSeqCompressFrameEnd`, `ICCompressorFree` |
| `vp6vfw.dll` | Third party (On2 VP6, shipped with the game) | Video codec for cutscenes/TV | VFW codec loaded through `msvfw32.dll` (`University Life/VP6/vp6vfw.dll`, `Best of Business/VP6/vp6vfw.dll`) |
| `ijl15.dll` | Third party (Intel JPEG Library, shipped in `TSBin`) | JPEG decoding/encoding | Present in `TSBin/ijl15.dll` (both versions) |
| `kernel32.dll` | Windows | Files, threads, memory, events, DLLs | 235 functions (`CreateFile*`, `VirtualAlloc*`, `WaitForMultipleObjects`, `LockFileEx`, etc.) |
| `user32.dll` | Windows | Window, messages, input, clipboard, cursors | 85 functions (`PeekMessageA`, `DispatchMessageA`, `GetKeyState`, `SetCursor`, `CreateIconIndirect`, `MessageBoxA`, etc.) |
| `gdi32.dll` | Windows | GDI surfaces, fonts, DIBs | 13 functions (`CreateDIBSection`, `CreateCompatibleBitmap`, `GetDeviceCaps`, `GetDIBits`, `SetDIBits`, etc.) |
| `advapi32.dll` | Windows | Windows registry and security | 25 functions (`RegOpenKeyExA`, `RegQueryValueExA`, `RegSetValueExA`, `RegCreateKeyExA`, `RegCloseKey`, `GetUserNameA`, etc.) |
| `shell32.dll` | Windows | User folders (`Documents`) and shell | 5 functions (`SHGetFolderPathW`, `SHGetSpecialFolderLocation`, `SHGetPathFromIDListA`, `SHGetMalloc`, `ShellExecuteA`) |
| `ole32.dll` / `oleaut32.dll` | Windows | Basic COM and variants | `CoInitialize`, `CoInitializeEx`, `CoCreateInstance`, `CoUninitialize`, `SysReAllocString`, `VariantCopy` |
| `imm32.dll` | Windows | IME text input | 8 functions (`ImmGetContext`, `ImmReleaseContext`, `ImmGetCompositionStringW`, etc.) |
| `ws2_32.dll` / `iphlpapi.dll` | Windows | Network / sockets | 39 Winsock2 functions (`WSAStartup`, `socket`, `connect`, `send`, `recv`, `getaddrinfo`) + `GetAdaptersAddresses` |
| `bcrypt.dll` / `crypt32.dll` | Windows | Cryptography | `BCryptOpenAlgorithmProvider`, `BCryptGenRandom`, `CryptProtectData`, `CryptUnprotectData` |
| `version.dll` | Windows | Reading file versions | `GetFileVersionInfoSizeA`, `GetFileVersionInfoA`, `VerQueryValueA` |
| `core/activation.dll` / `GDF.dll` | EA / Origin | DRM activation and Windows metadata | Only static import in EA (`core/activation.dll`) |

## 4. Graphics

| Field | Value | Evidence |
|---|---|---|
| API | **Direct3D 9** (`d3d9.dll`: `Direct3DCreate9`) + statically linked **D3DX9**. EA 2008 also includes `PIXO_RST` / `PIXO_2D` sections (Pixomatic software rasterizer) | `rabin2 -i`, `rabin2 -z` (`Direct3DCreate9`, `d3d9.dll`), `rabin2 -S` |
| Shader format and version | D3D9 bytecode (`vs_1_1`, `vs_2_0`, `vs_2_x`, `vs_3_0`, `ps_2_0`, `ps_2_a`, `ps_2_x`, `ps_3_0`) assembled dynamically with `ID3DXFragmentLinker` (5.04.00.2904) | `rabin2 -z` on `Sims2EP9.exe` (`ID3DXFragmentLinker::LinkShader`) |
| Where the shaders are and how many | Packed inside `TSData/Res/Materials/Materials.package` and `TSData/Res/Catalog/Materials/Materials.package` in the base game and expansions; exact count pending DBPF extraction | `find` on EA and Steam + strings `materials.package`, `shaderSource`, `endShaderSource` |
| Resolutions and window modes | Configured by `TSData/Res/CSConfig/Graphics Rules.sgr` and `Video Cards.sgr` | `.sgr` files in `SP9/TSData/Res/CSConfig/` and `EP9/TSData/Res/CSConfig/` |

## 5. Audio, input and video

| Field | Value | Evidence |
|---|---|---|
| Audio | **DirectSound** (`DSOUND.dll`: `DirectSoundCreate`) + `WINMM.dll` (`mmio*`). **Does not use `mss32.dll`** | `rabin2 -i` and `rabin2 -z` |
| Input | Win32 messages (`user32.dll`: `GetKeyState`, `SetCursor`, `PeekMessageA`) + `imm32.dll` (no `dinput8.dll` in imports) | `rabin2 -i` |
| Video | Video for Windows (`avifil32.dll` + `msvfw32.dll`) with the **On2 VP6** codec (`vp6vfw.dll`) | `rabin2 -i` and `find` (`vp6vfw.dll`) |

## 6. Platform and account

| Field | Value | Evidence |
|---|---|---|
| Steam | **`steam_api.dll`** (present and imported in the clean `Sims2EP9.exe` of the Steam Legacy Collection) | `rabin2 -l` on the clean `Sims2EP9.exe` (Steam) |
| Microsoft / Xbox account | None | `rabin2 -l` |
| Anti-cheat or DRM | EA Ultimate Collection uses `.ooa` + `core/activation.dll`. The clean Steam Legacy Collection uses a `.bind` section (SteamStub) | `rabin2 -S` and `rabin2 -l` |
| Network and multiplayer | Offline game; uses `ws2_32.dll`, `wininet.dll` and `iphlpapi.dll` | `rabin2 -i` / `rabin2 -l` |

## 7. Data and paths

| Field | Value | Evidence |
|---|---|---|
| Own file formats | `.package` (DBPF), `.sgr` (graphics/card rules), `.nlo` (lighting), `.cheat`, `.xml` | `find` in `TSData/Res/` |
| Where it saves games | `Documents\EA Games\The Sims 2 Ultimate Collection\` (or `The Sims 2 Legacy\`), resolved via `SHGetFolderPathW` | `rabin2 -i` + inspection of the prefix |
| Where it saves configuration | Windows registry (`Software\EA Games\The Sims 2`, `SOFTWARE\EA GAMES\The Sims 2 SE`) and files in `Documents` / `CSConfig` | `rabin2 -z` |

## 8. Dependencies and owner (step 4 of *New game*)

| Dependency | Owner | Status |
|---|---|---|
| 32-bit x86 + **x87** to ARM64 CPU translation (`x86_recomp`) | `macky-core` | Added to the PLAN (extended with Sims 2's x87 requirement) |
| Direct3D 9 → Metal (`render_core`: `IDirect3DDevice9` + `d3d9.dll`) | `macky-core` | Exists in the PLAN (`render_core`), added to the table of requested components |
| D3D9 bytecode shaders + dynamic assembly with `ID3DXFragmentLinker` | `macky-core` | Added to the PLAN (requires fragment/assembly support or pre-translation of `Materials.package`) |
| `win32_shims`: Files/VFS, Registry (`advapi32`), Memory (`VirtualAlloc`), Window/Input (`user32`, `imm32`), `shell32` | `macky-core` | Exists in the PLAN (`win32_shims`), added to the table of requested components |
| Audio (`dsound.dll` + `winmm.dll` `mmio*`/`timeGetTime`) | `macky-core` | `dsound` exists in the PLAN; `winmm` added to requested components |
| Video (`avifil32.dll`, `msvfw32.dll`, `vp6vfw.dll` codec) | `macky-core` | Added to the PLAN |
| Minimal network (`ws2_32.dll`, `iphlpapi.dll`) and `ole32`/`gdi32`/`version`/`bcrypt` | `macky-core` | Added to the PLAN |
| GPU profile in `Graphics Rules.sgr` / `Video Cards.sgr` and loader for cumulative `.package` files | `sims2-mac` | Documented in `sims2-mac/PLAN.md` |
| Unpacking/loading `.ooa` + `core/activation.dll` in the EA copy | Open | Blocking for running EA's `Sims2EP9.exe` directly (see Risks) |

## 9. Risks

1. **`.ooa` / `core/activation.dll` layer in the EA copy:** It hides the real import table of `Sims2EP9.exe` (2008) and blocks startup without the EA App. We must work out how the legitimate copy behaves or define the technical approach in `AGENTS.md` (open decision).
2. **`ID3DXFragmentLinker` at runtime:** Unlike games with fixed precompiled shaders, *The Sims 2* links shader fragments (`vs_1_1`..`vs_3_0`, `ps_2_0`..`ps_3_0`) at runtime from `Materials.package`. `macky-core`'s shader translator must account for how to extract/precompile every possible combination at install time.
3. **x87 precision:** The simulation/camera code uses x87 instructions heavily; rounding errors when translating to NEON can affect physics or animations.
