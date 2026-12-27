# sims2-mac

First read the org rules in `../AGENTS.md` and the symptom index in `../macky-core/docs/sintomas.md`.

@../AGENTS.md

## Status

**Pleasantview 3D running live on native Apple Silicon Metal 4** (no Rosetta or Wine: green grass, clean streets, water with reflections, houses, trees, CoreAudio audio, the whole neighborhood UI and the Families panel). As of 2026-12-09 (`main`: `macky-core` `23f434d`, `sims2-mac` `66014f1`):

- **Translation engine** (native module, built with coverage): `sims2_native.dylib` has **42,335 native functions** (ABI `0xa6f3e4f8`, built in about 77 s). Live: about **590 M x86 steps/s with 1.3 % interpreted**. A translation engine with a stale ABI leaves everything in the interpreter (about 49 M steps/s), so check this first if the game is slow.
- **Translation engine frozen (Esteban, 2026-12-09):** it works very well, so keep it. Do not regenerate or replace it, keep `native_module=` in `launch.cfg`, and do not move Sims 2 to `macky-core`'s coverage-free translation; revisit once that translator is stable. Warn him before any `macky-core` change to the module ABI reaches this game.
- **Spatial audio:** verified live; with 5.1, the mix goes through `AUSpatialMixer` (`macky-core` `c855530`).
- **UI:** click sounds work, clicks land where the pointer is, and Cmd+A works in text fields.
- **Game Mode:** macOS turns it on in native full screen; `LSSupportsGameMode` comes from `macky_game_info_plist()` (`macky-core` `89ce071`).
- **Direct full screen:** no bars and the Metal HUD says `Direct` (`macky-core` `2e8b7e0`, `sims2-mac` `0195326`).
- **Tests:** `ctest` **7/7** here (`macky-core`'s tests are not included by default); `macky-core`'s `macky test` **68/68** in all three modes.
- **Live validation 2026-12-10** (scripts in `guiones/`; evidence in each issue):
  - **Closed after Esteban confirmed live:** #19 (shims; clicks in a window and in full screen) and #27 (Spanish: only `Res/Locale/Spanish/*` open).
  - **Working:** family portraits; entering a lot (Live in Spanish); CAS; drags; focus; quitting by the red button (clean exit).
  - **Bugs found, not fixed here:**
    - Hand and other cursors never show; only the loading clock does (#28).
    - The game keeps a clipboard apart from macOS (#20).
    - "Preparing the game" did not find `clang++` with full Xcode selected, now fixed in `macky-core` #108 (#29).
  - **#26 barn roof:** the lavender roof in Riverblossom is most likely EA's snow pass under the neighborhood light, still to compare with the Steam copy.
  - **Still to see live:** saving and loading, and the white hover with a red X.

Pending work is in the [sims2-mac Project](https://github.com/orgs/MackyGames/projects/3).

**Agreed order:** we work with `~/Downloads/rld-s2mg/Sims2EP9.exe` (paired with EA's data) until the game opens and passes every test. No DRM mechanism is touched before that; afterwards come, in this order, Steam, EA and SecuROM/disc check. If something fails inside that exe's SecuROM code, it is an interpreter bug.

## How to run it

```bash
# Build, sign, register with LaunchServices and run tests
cd /Users/eloboguerrero/GitHub/MackyGames/sims2-mac
cmake --build build && codesign --force --deep --sign - build/TheSims2.app && codesign --verify --deep --strict build/TheSims2.app
/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister -f build/TheSims2.app
# macky-core's tests are not included by default; to include them: cmake -S . -B build -DMACKY_BUILD_TOOLS=ON -DMACKY_BUILD_TESTS=ON
ctest --test-dir build --output-on-failure

# Run live with the log captured
build/TheSims2.app/Contents/MacOS/TheSims2 > /tmp/sims2_live.log 2>&1 &

# Regenerate sims2_native.dylib after capturing new coverage (running with MACKY_COVERAGE=...)
# FROZEN for now (see Status): do not run this over the current module.
cmake --build build --target macky_recomp   # games do not build it by default
build/macky_core/macky_recomp ~/Downloads/rld-s2mg/Sims2EP9.exe \
  --coverage "$HOME/Library/Application Support/MackyGames/TheSims2/coverage-rld-s2mg" \
  --lift-section .securom \
  --out "$HOME/Library/Application Support/MackyGames/TheSims2/sims2_native.dylib.new" \
  --work-dir /tmp/macky_recomp && \
  mv "$HOME/Library/Application Support/MackyGames/TheSims2/sims2_native.dylib.new" \
     "$HOME/Library/Application Support/MackyGames/TheSims2/sims2_native.dylib"
```

- **Performance data from friends** (pipelines and coverage, NX2Apple style: `pso_user.tsv` → `pso_manifest.tsv` per game). Generic module `macky/diag_export.hpp` from `macky-core`; no network, the friend sends the zip themselves.
  1. **Ask for it like this:** "Open The Sims 2, play for 15-20 minutes (neighborhood, houses, build and buy, no odd stutters), close it, open it again and go to **Help > Send performance data…**. It leaves a `.zip` on your Desktop; send it to me." The coverage map only exists if the game ran with `MACKY_COVERAGE="$HOME/Library/Application Support/MackyGames/TheSims2/coverage-rld-s2mg"` and it is written when the game closes; pipelines are always saved.
  2. **The zip** (all metadata): `info.txt` (exe SHA-256, versions, Mac/GPU/macOS), `pso_user.tsv`, `coverage/exec.bin` + `coverage/edges.txt` and `log.txt` without personal paths.
  3. **Import** (a folder with the zips or loose zips; first without `--apply` to see what each friend contributes). The importer needs `macky_pso_seed`, which games do not build by default: build it in `build/` and pass its path.

```bash
cmake --build build --target macky_pso_seed
../macky-core/tools/import_friend_data ~/Downloads/zips-amigos --game sims2-mac --pso-seed build/macky_core/macky_pso_seed            # preview
../macky-core/tools/import_friend_data ~/Downloads/zips-amigos --game sims2-mac --pso-seed build/macky_core/macky_pso_seed --apply    # writes data/
git add data && git commit    # on a branch, then a PR; data/pso_manifest.tsv and data/coverage/<sha256>/, never the zip or the log
```

  After a local run, make the zip yourself once the game has closed: `info.txt` (`format=macky-diag-1`, `game=sims2-mac`, `exe_sha256=` from `data/exe_sha256.txt`), `pso_user.tsv` (from `~/Library/Application Support/MackyGames/The Sims 2/shader_cache/`) and `coverage/exec.bin` + `coverage/edges.txt` (from `~/Library/Application Support/MackyGames/TheSims2/coverage-rld-s2mg/`). Import it with the same command.

  The importer rejects zips with another exe (`data/exe_sha256.txt`), unexpected files, broken edges or coverage of a different size; it drops corrupt pipeline lines and deduplicates. Afterwards rebuild the `.app` (CMake copies `data/pso_manifest.tsv` to `Resources/`) and regenerate the `.dylib` with `macky_recomp --coverage data/coverage/<sha256>`.

- **Development console** (module `macky/dev_console.hpp` from `macky-core`): menu View > "Development console" (⌥⌘D), a floating panel with state (running / stopped / possibly hung after 5 s without progress), steps/s, FPS and draws per frame, RAM (RSS), last interpreted EIP, whether native ARM64 code is active, and the tail of the log (200 lines, copy button). It only exists with the flag; without it there is no menu, no threads and no pipes. Enable it with `MACKY_DEV_CONSOLE=1` in the environment or with `dev_console=1` in `launch.cfg`:

```bash
MACKY_DEV_CONSOLE=1 build/TheSims2.app/Contents/MacOS/TheSims2 > /tmp/sims2_live.log 2>&1 &
```

- **Launcher:** the app opens `TheSims2Launcher`, which installs the copy and starts the game. Flows, files and how to check it: [docs/launcher.md](docs/launcher.md).
- **Full screen:** the green button or Ctrl+Cmd+F enters native full screen (Game Mode and `Direct`). At startup the first of these that is set wins: `MACKY_PANTALLA_COMPLETA=1|0`, `pantalla_completa=1|0` in `launch.cfg`, how the game was at its last normal exit (`pantalla_completa.cfg`), and otherwise a window. Details in `../macky-core/docs/modo-juego.md`.
- **Metal HUD:** `MTL_HUD_ENABLED=1` shows it; in full screen the presentation line must say `Direct`, and the log prints `[present] pantalla completa: Direct (sin compositor)`.

```bash
MTL_HUD_ENABLED=1 MACKY_PANTALLA_COMPLETA=1 build/TheSims2.app/Contents/MacOS/TheSims2 > /tmp/sims2_live.log 2>&1 &
```

- **Measure the neighborhood hands-free:** `MACKY_AUTOCLICK="<virtual s>:<x>,<y>;..."` left-clicks at game coordinates when the virtual clock passes each time (measurement only), and `MACKY_PERF_LOG=5` prints every 5 wall-clock seconds steps/s, Present/s (with `MACKY_DEV_CONSOLE=1`), virtual/wall and % interpreted. With the 1604×1008 window, the neighborhood selector appears around t≈88 s: `95:1088,476` goes to the Pleasantview page and `100:611,483` opens it (the neighborhood draws around t≈115 s).
- **Hands-free test script:** `MACKY_GUION=<file>` makes the game run a script (wait, click, key, PNG capture, quit) and write `MACKY_GUION paso N ok|fallo` per step; watch it with `../macky-core/tools/macky run build/TheSims2.app --env MACKY_GUION=$PWD/guiones/abrir_barrio.txt --until "MACKY_GUION fin" --fail "MACKY_GUION .* fallo" --max 300`. Examples in [guiones/](guiones/README.md); format in `../macky-core/docs/guion.md`. Prefer it to `MACKY_AUTOCLICK` for new tests.
- **The game's `MessageBoxA/W`** open a native macOS dialog (the emulator waits). For headless runs (`--max-steps`, tests) use `MACKY_MSGBOX=yes|no|ok|cancel|ask` (default `ask`): it returns that button if it exists for the `uType`, otherwise the default button, and logs it to stderr. The startup question `0x40014` (low disk space, `0xee8888`) requires `yes` to continue.
- Local configuration lives in `~/Library/Application Support/MackyGames/TheSims2/launch.cfg` (outside git).
- Saved games and user files go straight to `~/Documents/Games/The Sims 2/` via `macky::ConfigureGameSaveRoot("The Sims 2", "EA Games/The Sims 2")` (with `Keep Downloaded` in iCloud).
- If you change the shader translator (`d3d9_shader_translator.cpp`), delete `~/Library/Application Support/MackyGames/The Sims 2/shader_cache` before testing so you don't load stale MSL.
- To isolate Metal 4 vs Metal 3 regressions, launch with `MACKY_GPU_LEGACY=1`.

## Preparing the game (first run)

`macky::prepare::RunPrepareScreen` (`macky/prepare_screen.hpp` from `macky-core`, called only once from `main.cpp` after choosing the exe) uses `macky/prepare.hpp`: module in `~/Library/Application Support/MackyGames/TheSims2/sims2_native.dylib` (+ `.meta`), helper `Contents/Helpers/macky_recomp` (with `--lift-section .securom`) and coverage `Contents/Resources/coverage/<sha256>/` copied from `data/coverage/` by CMake (`macky_bundle_recomp`). First time: the loading screen with the stage and its count (native code n/N); it does not offer to skip the build (`ScreenParams::brief`, Esteban's decision, 2026-12-26); without the Command Line Tools it explains why and **I** launches `xcode-select --install`. With a valid old module it starts with that one and rebuilds in the background (activated at the next launch). Pipelines n/N appears in the window title (they run inside `CreateDevice`).
- A `--native-module <path>` or `native_module=` in `launch.cfg` takes precedence and skips preparation; `--no-prepare` or `MACKY_PREPARE=0` turn it off; `MACKY_RECOMP=<path>` points to a `macky_recomp` outside the bundle (development).
- A hand-made `sims2_native.dylib` (no `.meta`) is adopted if its ABI and image hash match; it is never replaced unless the exe, the ABI or the bundle coverage changes, or the seed asks for it.
- To test it without touching the user's module: a separate `HOME`, or delete only one copy, and run `build/TheSims2.app` (see the validation run in the commit).

## How we operate in this repo

- **Diagnose before editing:** for any crash or visual glitch, first read `/tmp/sims2_live.log` and disassemble the exact address (`objdump -d --x86-asm-syntax=intel --start-address=0x… --stop-address=0x… ~/Downloads/rld-s2mg/Sims2EP9.exe`). Never guess or patch symptoms.
- **Fixes in batches, not one at a time:** if an opcode or COM method is missing, sweep the whole related family (e.g. the whole x87/SSE2 block or all the D3D9 interfaces) with unit tests so you don't get stopped again and again.
- **Always verify fully:** after every change in `macky-core` or `sims2-mac`, build `TheSims2.app`, sign with `codesign --verify --deep --strict`, run `ctest --test-dir build --output-on-failure` and commit only your files (if another session is working in `macky-core`, never touch or `git add -A` other people's files).
- **Communication:** direct Colombian Spanish, no beating around the bush or long lists; pick the best technical path and explain any new concept in one sentence. Confirm in one sentence before deleting user files (including `Thumbnails/` or saves).

## What belongs to Sims 2 and what lives in `macky-core`

- **DBPF reader** (`.package`): `macky::formats::DbpfArchive` (`macky/formats/dbpf.hpp`), with its test in `macky-core`'s `ctest`. Only what is specific to Sims 2 stays here: extracting `shaderSource` blocks (`shader_prep.cpp`) and the language mapping (`language.cpp`).
- **Loading screen:** looks like the game's own. `src/boot_art.mm` reads the plate and the logo from the player's copy at run time (`ui.package`; never in git) and `src/boot_screen_original.mm` draws them through `Style::render`; without that art, `src/boot_screen_sims2.mm` draws our own version. One bar for the whole start (`macky::progress::Plan` in `main.cpp`: `shaders`, `native`, `engine`; the Steam copy has `steam` before `engine`, while Steam's protection unlocks the exe, and says on the screen when it refuses), each stage as long as it takes on this Mac (`<state>/loading.tsv`); a stage already converted shows full from the start. Everything is grey, logo included, while something is being converted, and a splash of paint brings the color back when it ends (Reduce Motion: a fade); with nothing to convert it is in color from the start. White text: the stage with its count, and under it a joke (`sims2.joke.*`, `include/sims2/loading_jokes.hpp`; none comes back until the 40 have been seen, `<state>/jokes.txt`), both centered in the last row of tiles. Stage texts: `macky.loading.*` in macky-core. Preview without the game: `sims2_loading_preview <game folder>`.

## Findings

- **Main binary (EA Ultimate Collection):** `Fun with Pets/SP9/TSBin/Sims2EP9.exe` (PE32 x86, compiled 2008-10-11, base `0x400000`). Uses **x87** instructions heavily.
- **Audio:** Does not use Miles Sound System (`mss32.dll`). Uses `dsound.dll` (`DirectSoundCreate`) + `winmm.dll` (`mmio*`, `timeGetTime`).
- **Graphics and shaders:** Direct3D 9 (`Direct3DCreate9`) + static D3DX9 with `ID3DXFragmentLinker` (`vs_1_1`..`vs_3_0`, `ps_2_0`..`ps_3_0`) that links fragments from `TSData/Res/Materials/Materials.package`.
- **Clean binary (Steam Legacy Collection):** `EP9/TSBin/Sims2EP9.exe` (PE32 x86, compiled 2025-04-07, base `0xa0000000`, 18.6 MB). Imports `steam_api.dll`, `d3d9.dll`, `dsound.dll`, `winmm.dll`, `wininet.dll`, `avifil32.dll`, `msvfw32.dll` and has a `.bind` section (SteamStub).
- **RAM > 4 GB bug in 32 bits:** In Sikarugir's `Graphics Rules.sgr` they had patched `$memory < 1024 -> 4096` because a 24 GB Mac overflows `GlobalMemoryStatus` in 32 bits; `win32_shims` reports 4095 MB (the exe is Large Address Aware, so virtual memory also goes at ~4 GB). Sikarugir's patch also pinned `freeMemory` at 2048; Steam's EP9 script does not use that variable.
- **`Graphics Rules.sgr` parser:** `nGZCommandParser` (`0xcfe520` decides which command runs in an inactive branch; handlers for `elseif`/`else`/`endif` at `0xd026b0`, `0xd028e0`, `0xd02a20`). It keeps a stack of 8-byte entries at `[[this+0xc]+0xd8]`; byte `+5` marks "there was already an else". It splits tokens with the CRT's `strspn`/`strcspn` (`0xe61c60`/`0xe61c10`).
- **`NVCPL.dll`:** `0x1087ad0` loads `NvCplGetDataInt` with `GetProcAddress` and calls it as `__cdecl` (`add esp, 8`). We answer `FALSE` so it takes the generic GPU path.
- **CPU detection:** `0xeba570` and the following routines test 16-bit `DIV`, the EFLAGS AC bit and `CPUID`.

- **GZ threads:** `0x418365` sleeps with `SleepEx(ms, TRUE)` and `0x418528` wakes it by queuing an empty APC (`0x622aa7` = `ret 4`).
- **Audio mixer (SND thread, `0x10a8831`):** aims at a 10 ms tick with `Sleep(ebx - now)` clamped to [1, 200]; with a `Sleep` that advances the global clock it eats the CPU.
- **Window:** class registered at `0x697ba6`, wndproc `0x6973d0` (finds its object with `GetWindowLong(GWL_USERDATA)`); the message loop is at `0xee85b0`; on every tick `0x6948f0` calls `InvalidateRect` + `UpdateWindow` and the game draws in `WM_PAINT`.
- **MSVC `_ftol2` (`0xe5c948`):** 64-bit `fistp` + `add ecx,0x7fffffff` / `sbb eax,0` to truncate; it depends on `ADD` with an immediate setting CF.
- **Video memory:** the engine reads it with DxDiag (`CLSID_DxDiagProvider`); without it, `Graphics Rules.sgr` falls back to 32 MB. We report 2047 MB; the engine rounds it and logs `Texture memory: 2048MB`, and stores `deviceLocalVideoMemorySizeDefault` as `uintProp 2147483648` (unsigned, does not overflow). RAM: `Memory: 4096MB`, `Free memory: 3840MB`. The script's integer variables live as floats at `[obj+0x20]` (`textureMemory` = index 10, filled by `0x108d372` from `0x1089700`).
- **UI:** images from `ui.package` → EA's own YCbCr codec (`0x10b12a0`, header size at `word [hdr+0x10]`/`[hdr+0x12]`) → atlas page → `D3DXLoadSurfaceFromMemory` (`0xd89f36`, from `0x6a3243`) in 256×256 tiles with a 1 px border.
- **EA logo video:** `TSData/Res/Movies/ealogo_audio.movie` is EA MAD (512×384, 30 fps, EA R1 ADPCM audio; ffmpeg reads it as `eamad`). The player fits the frame with aspect ratio at `0x10b3570` into `[obj+0xec]`/`[obj+0xf0]`, which `0x10b1410` sets from its window's rectangle (`0x5afa46`, width = `[w+0xc0]-[w+0xb8]`, method `0x6ef6ec`). The YCbCr→RGB conversion is at `0x10b12a0`; the tiles are uploaded by `0x67f9fe` → `0x6a3080` → `D3DXLoadSurfaceFromMemory`.
- **`ui.package` images:** 97 % are 32-bit TGA without RLE compression (1075 of 1096 resources of type `0x856DDBAC`), the rest JPEG and BMP. EA's image library (Gimex) has TGA (`0x75f2ab` validates the header), BMP, JPEG (IJG) and PNG (libpng) modules statically linked.
- **Window size:** the engine takes the monitor's work area at `0x688190` (starts from 800×600 and then calls `GetMonitorInfo` through the `multimon.h` wrapper at `0x687e80`) and centers the window at `0x696200`. If `GetMonitorInfo` fails, it uses the unfilled structure. The whole UI inherits the root window's width (`0x6fc6f4` raises it to a minimum of 8).
- **Typed text:** wndproc `0x6973d0`; `WM_KEYDOWN/SYSKEYDOWN` → `0x694b10` (event 5), `WM_KEYUP` → `0x694b90` (event 6), `WM_CHAR` → `0x697230` (event 4, signed byte). The ctor `0x697ad0` stores at `[window+0x90]` the `atol` of `GetLocaleInfoA(LOWORD(GetKeyboardLayout(0)), 0x1004)`; if it is not 8 (or 0x10 because `atol` = 0), `0x412273` does not convert and the text field stays empty. The host sends `WM_CHAR` from `SDL_TEXTINPUT` in cp1252 (`macky/win32_keyboard.hpp`); the game does not call `GetFocus`, only `GetActiveWindow` (`0x694980`) and `GetKeyState(VK_MENU)` (`0x6947e0`).
- **`Region` and `The Sims 2 SE` registry:** `0x10a0ac0` (vtable `0x12df270`) reads `Region` from `HKLM\SOFTWARE\EA GAMES\The Sims 2` and only recognizes regional SKUs (`14917`→1, `14917EKRTCCD`→2, `14917SCCD`→3, `EMW-4164`→4, `14917TH`→5, `14917HU`→6, `MXHG8004261`/`MXHG7704637`→7); any other value, or its absence, gives 0. The real UC install (EA App bottle) has `Region="14726"` (code 0) and is seeded the same way. `0xeff200` opens `SOFTWARE\EA GAMES\The Sims 2 SE` to read `StagingDir`; that key does not exist in the real UC, so its absence is correct and it is not seeded.
- **SecuROM in the `rld-s2mg` exe:** sections `Stext`, `Sdata`, `.securom` (0x1e58000, 18 MB). Routines such as the window layout one at `0x6fc375` jump into its virtual machine with `jmp [0x1eb2520]` and return to addresses whose static code does not match the code that runs.

## Open

- **`.ooa` / `core/activation.dll` layer:** EA's `Sims2EP9.exe` is wrapped by `.ooa` (Origin Online Activation), which hides its static import table. A strategy for running without depending on the EA App is still to be defined.
- **Body Shop and `.Sims2Pack`:** `TS2BodyShop.exe` and `PackageInstaller.exe` only ship on the original discs / EA's *Ultimate Collection* (`Fun with Pets/SP9/CSBin/`); still to define how to guide *Legacy Collection* (Steam) users who want to use Body Shop, and to replicate `PackageInstaller`'s UI faithfully in native code.
- **Board:** Project [sims2-mac](https://github.com/orgs/MackyGames/projects/3) on GitHub (`Backlog`, `In progress`, `Done`; each task is a sub-issue of an epic). Rules in the root `AGENTS.md`.

## Shared cache and seeds (opt-in)

The system lives in `macky-core` (see its `AGENTS.md` and `infra/cache-worker/README.md`); here it is only wired up, in `src/main.cpp`, with `game_id = "sims2-mac"`:

- **Uploads off for now (2026-12-02, Esteban's decision):** `kDefaultSharedCacheUrl` is empty. Without a URL there is no dialog, no menu item, no uploads and no seeds. Data is merged by hand with `import_friend_data` after each run; this resumes when the repos go up to GitHub. To test it: `cache_url=https://macky-cache.mackygames.workers.dev` in `~/Library/Application Support/MackyGames/TheSims2/launch.cfg`; `semilla_url=` only if the seed comes from another source (default `<cache_url>/v1/seed/sims2-mac/<sha256 of the exe>/`).
- **`coverage=1` in `launch.cfg`:** records coverage without `MACKY_COVERAGE` (in `.../TheSims2/coverage-rld-s2mg`). The test copies handed out to friends have it on.
- **Consent:** asked only by the launcher, once, on the last screen of the first run, which explains how sharing works; buttons "Share" and "Don't share", neither preselected. The game never asks (`ask_consent = false`): with no answer nothing is sent. Kept in `cache_compartida.cfg`; reversible in the launcher's Settings and in *Help > Share build cache*. It is sent only on a normal exit (the game quit through its menu or the window was closed), never after a crash.
- **Data that reaches this repo** with `macky-core/tools/import_friend_data --from-r2 --game sims2-mac --apply`: `data/pso_manifest.tsv` and `data/coverage/<sha256>/`. `data/exe_sha256.txt` is the Worker's allow list (`scripts/sincronizar_juegos.py`).
- **Signed seed:** on launch it downloads `version.json` and the companion files; if there is new coverage it leaves `cache_compartida/recompilar.flag` in that folder (`on_seed` hook; wiring it to the `.dylib` rebuild in "Preparing the game" is still missing: open).

## Languages (app and game)

The app's own interface uses `macky/locale.hpp` (see the section on the languages of the app's own interface in `macky-core/AGENTS.md`): the language comes from macOS mapped to the game's 22, or from a one-time native picker if there is no match, and the same code configures the game. The game's tables (boot and status screen, `sims2.*` keys): `locale/<code>.strings`, review status in `locale/REVIEW.md` (all to be reviewed). Test: `ctest -R sims2_language`.

- **Install languages (EA's UC, `TSData/Res/Locale/`):** English (base files, no folder), UK English, French, German, Italian, Spanish, Dutch, Danish, Swedish, Norwegian, Finnish, Brazilian Portuguese, Portuguese, Polish, Russian, Czech, Hungarian, Japanese, Korean, Simplified Chinese, Traditional Chinese, Thai (22). Each folder has `UI/ui.package` and `Movies/ealogo_audio.movie`; the game's text comes from each language's `UIText.package`. Hebrew and the engine's other ids have no folder: they are not offered.
- **How the game picks the language** (Ghidra on `Sims2EP9.exe` rld-s2mg, without copying code): the engine stores an id 1..0x2c in its language object; the name of that id (`0x10c249f`) is the folder `Locale\<name>` (`%Language%`); the id comes from the LCID (`0x10c1c1c` uses `GetUserDefaultLCID`, id → LCID table at `0x10c1c32`); and the audio director (`OnStart`, `0xee3704`) reads the `Language` DWORD from `<product key>\1.0` and passes it through table `0x145942c` (installer index → engine id). The real registry of the Spanish install (`system.reg`, `Wow6432Node\EA GAMES\The Sims 2`) has `Language="es_ES"`, `Locale="es_ES"`, and under `...\1.0` `Language=5` (dword) with `LanguageName` = `es_ES` in the base game and `Spanish` in Fun with Pets.
- **Mapping** (`src/language.cpp`, verified against those tables in `test_language`): BCP 47 code → engine id → LCID → installer index → folder. E.g.: `es` → 6 → `0x040a` → 5 → `Spanish`; `pt-BR` → 35 → `0x0416` → 10; `zh-Hant` → 18 → `0x0404` → 18; `nb` → 10 → `0x0414` → 22 (`Norwegian`); `en-GB` → 2 → `0x0809` → 19 (`UK English`).
- **How it is configured at startup** (`main.cpp`): after `SDL_Init` the language is resolved (`macky::locale::Init`), `macky::SetGuestLcid(lcid)` sets the guest LCID and `SeedSims2Registry` writes `Language` and `Locale` (strings, `es_ES`...) under `HKLM\SOFTWARE\EA GAMES\The Sims 2` and the Fun with Pets product, and `Language` (dword) + `LanguageName` under their `\1.0`. English keeps exactly the usual values (`English US`, `en_US`, 1, `English U.S.`). Only `es_ES` was read from a real registry; the other `xx_XX` follow that pattern (`no_NO` for Norwegian is an assumption).
- **Still to verify by running the game** (this branch did not launch it): that the engine picks the language folder with these three mechanisms together and that non-Latin languages (ja, ko, zh, th, ru) draw correctly with `GetACP` at 1252; if not, the guest code page has to be decided with Esteban.
