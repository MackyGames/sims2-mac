---
summary: How to read Sims2EP9.exe (rld-s2mg): Ghidra headless project, decompiled export, SQLite xref index, D3D9 call map, where it lives (sims2-mac/re/, git-ignored), how to regenerate it, caveats of the SecuROM build
tier: proven
last_verified: 2026-11-30
review_by: 2027-05-30
sources:
  - publisher: Sims2EP9.exe (rld-s2mg build, PE32 x86, MSVC, SecuROM sections)
    url: file:///Users/eloboguerrero/Downloads/rld-s2mg/Sims2EP9.exe
  - publisher: Ghidra 12.1.4 headless
    url: file:///Users/eloboguerrero/Library/Application%20Support/craft-anything/engines/ghidra/ghidra_12.1.4_PUBLIC
---

# Reading Sims2EP9.exe

> Same flow as `sims1-engine-arm/.claude/knowledge/exe/reverse-engineering-setup.md`, adapted to a SecuROM build.
> Addresses `0x…` are virtual addresses (image base 0x400000, `.text` 0x401000–0x11d3000).

## Where everything lives
<!-- tags: topic=reverse-engineering; platform=macos; concern=quality; keywords=ghidra, decompile, re/, gitignore, xrefs.sqlite, fn.sh -->
- **Everything is in `sims2-mac/re/` (main checkout), ignored by git.** `re/.gitignore` holds a single `*`, and the root `.gitignore` also lists `re/`. The decompiled code is derived from copyrighted code and is never committed. 2026-11-30
- **Files:** `ghidra-proj/` (analyzed, untouched), `ghidra-full/` (completed copy; use this), `sims2-decomp-full.c` (160,893 functions, `// ==== <8-hex> <name>`), `sims2-decomp-full-fuera.txt` (what stays outside any function), `xrefs.sqlite`, `d3d9_calls.tsv`, `d3d9_queries.tsv`, `full-scripts/`, `fn.sh`. 2026-11-30
- **Read one function:** `re/fn.sh 00ef01bd` (8 lowercase hex digits). Find callers with `sqlite3 re/xrefs.sqlite "select caller,site from calls where callee='00ef01bd'"`. 2026-11-30
- **Decompile on the fly** (also for addresses the export lacks): `re/full-scripts/dec.sh ef0932` (read-only on `ghidra-proj`; set `GPROJ=ghidra-full`). It takes any address inside a function. 2026-11-30

## SQLite index (`re/xrefs.sqlite`)
<!-- tags: topic=reverse-engineering; platform=any; concern=quality; keywords=sqlite, xrefs, callers, strings, imports, vtables, rtti -->
- **Tables:** `functions(addr,name,namespace,size,thunk)`, `calls(caller,callee,site)` (303,838 direct calls), `strings(addr,kind,str)` (24,926), `string_refs(str_addr,func,site)`, `import_refs(import,func,site)` (1,259 Win32 call sites), `vtables(class,vtable,slot,func,fname)`. Addresses are 8 lowercase hex digits. 2026-11-30
- **Only 7 symbols have real names** (the export table: `GZDllGetGZCOMDirector`, five `OnStart@c…COMDirector`, …) and 33 classes come from RTTI (`.?AV…`, mostly STLport). Everything else is `FUN_<addr>`; use strings and callers to name things. 2026-11-30
- **`vtables` is heuristic:** runs of ≥3 consecutive pointers to function entries in `.rdata`/`.data`. Class is the RTTI name when `[vt-4]` is a valid complete object locator, otherwise `vt_<addr>`. It also holds some non-vtable pointer tables. 2026-11-30
- **Indirect calls (`call [reg+off]`) are not in `calls`.** Most of the game is COM-style virtual calls; find them by disassembling or with `d3d9_calls.tsv` for Direct3D. 2026-11-30

## Direct3D9 call map
<!-- tags: topic=graphics; topic=reverse-engineering; platform=windows; concern=compatibility; keywords=d3d9, vtable, CheckDeviceFormat, GetDeviceCaps, calls, prioritize -->
- **`d3d9_calls.tsv`** has interface, vtable offset, SDK method name, call-site count, up to 5 example sites and a confidence per row (111 rows, 5,523 sites). **`d3d9_queries.tsv`** lists `CheckDeviceType/Format/MultiSampleType/DepthStencilMatch/FormatConversion`, `GetDeviceCaps` sites with the constant arguments that are immediates (most arguments are not, so many show `?`). Scripts: `D3D9Calls.java`. 2026-11-30
- **Method is exact, interface is inferred.** A flow-insensitive pass types pointers from `Direct3DCreate9` → `CreateDevice` → `Create*/Get*` out-parameters, through registers, locals, globals, object fields (keyed by offset only) and return values of helper functions. Confidence: `alta` (exact typed local/global), `media` (typed field by offset plus matching argument count), `baja` (field-typed but the pushed argument count does not match). IUnknown methods are only reported when the type is exact. 2026-11-30
- **Counts are lower bounds and noisy:** the game wraps the device in its own classes, so many calls (`SetTexture`, `SetRenderState`, `DrawIndexedPrimitive` show 0–10 sites) go through a few wrapper functions that the pass cannot see through. Use the file to rank batches, not as a proof that a method is unused. 2026-11-30

## Ghidra on this Mac
<!-- tags: topic=reverse-engineering; platform=macos; concern=compatibility; keywords=ghidra, apple silicon, decompile native, java, heap, securom -->
- **The decompiler in craft-anything's `os/mac_arm_64/decompile` is x86_64, despite the folder name.** Check it with `lipo -archs`: plain `make ghidra_opt` builds x86_64 (Rosetta). Build arm64 with macky-core `tools/ghidra/build_decompiler.sh <ghidra_dir>`. Java: `JAVA_HOME=/opt/homebrew/opt/openjdk`. Heap: Ghidra 12 headless reads `GHIDRA_HEADLESS_MAXMEM` (`MAXMEM` is ignored). 2026-12-02
- **Ignore SecuROM when analyzing.** `full-scripts/SetNoExec.java` runs as pre-script and clears the execute flag of every block at or above 0x14c8000 (`Stext`, `Sitext`, `Srdata`, `Sdata`, `.securom`). Without it Ghidra spends its time (and logs thousands of "non-existing memory" errors) decompiling the VM. 2026-11-30
- **Timings (M-series, 8 cores):** import + autoanalysis 12 min; `CreateAll.java` 27 min; `CreateAll.java lenient` 18 min; `FixJT.java all` and `ExportFull.java` a few minutes each. 2026-11-30

## Rebuild
<!-- tags: topic=reverse-engineering; platform=macos; concern=quality; keywords=CreateAll, FixJT, ExportFull, Coverage, rebuild -->
- **Steps** (all in `re/full-scripts/`, `run.sh [-rw] <Script.java> args` works on `re/ghidra-full`):
  1. `import.sh` creates `ghidra-proj`; then `cp -R ghidra-proj ghidra-full` (delete lock files).
  2. `run.sh -rw CreateAll.java`, then `run.sh -rw CreateAll.java lenient`.
  3. `run.sh -rw FixJT.java all` (adds switch overrides for every function with a computed jump; `all` replaces the sims1 address list).
  4. `run.sh ExportFull.java <out.c>`, `run.sh Coverage.java <out.txt>`.
  5. `run.sh ExportXrefs.java <dir>` then `build_xrefs.py <dir> xrefs.sqlite`.
  `finish.sh` runs steps 2–5 in order. 2026-11-30
- **Coverage:** 161,295 functions; `.text` is 14,491,648 bytes and 96.009 % sits inside functions. Another 2.98 % (432 KB) is `CC`/`90`/`00` padding; the remaining ~1.0 % is 31 KB of instructions without a function, 64 KB of mixed data, 19 KB of defined data, 9 KB of pointer tables, 7 KB undefined and 16 KB of short garbage runs. 29 functions do not decompile (list in `sims2-decomp-full.c`, they carry a disassembly fallback). 2026-11-30

## Caveats of this build
<!-- tags: topic=reverse-engineering; platform=windows; concern=quality; keywords=objdump, securom, EH prolog, split functions, labels -->
- **`objdump -d` labels are wrong beyond the 7 exports.** It prints every address as `<?OnStart@cTSAppFWCOMDirector@@…+0xNNNN>` because that export is the nearest symbol. `0xef0969` is not "in OnStart"; the real `OnStart@cTSAppFWCOMDirector` at `0xee7b92` is a 10-byte stub that calls `FUN_00e5c86c`. 2026-11-30
- **Big functions are split into fragments** at the `__EH_prolog`/SEH tails, so decompiled code shows `unaff_EBP + -0x28` instead of locals and uses variables set in an earlier fragment. Read the disassembly next to it (`objdump -d --x86-asm-syntax=intel --start-address=… --stop-address=…`). 2026-11-30
- **Some stubs are SecuROM-wrapped** (`FUN_00799a0d` decompiles to an empty return; the real body is outside `.text`). Treat such helpers as opaque and infer the result from how callers use it. 2026-11-30
