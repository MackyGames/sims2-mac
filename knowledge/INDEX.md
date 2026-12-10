# INDEX — sims2-mac knowledge

> Router for this repo's knowledge. `kb search` includes it when run from this repo.
> Facts about the original game found by reading `Sims2EP9.exe` (rld-s2mg build) and the Aspyr Mac release; each rule cites its address or source.
> General DirectX, Metal and binary-translation knowledge lives in `../macky-core/knowledge/`.

| Base | File | What for |
|---|---|---|
| exe | `exe/reverse-engineering-setup.md` | How to read Sims2EP9.exe: Ghidra headless project, decompiled export, SQLite xref index, D3D9 call map, where it lives (`re/`, git-ignored), how to regenerate it, SecuROM caveats |
| exe | `exe/findings-neighborhood-crash-and-save-io.md` | Where the intro movie is driven, the IDNO crash when opening a second neighborhood (0xef095c), why saving calls SetEndOfFile tens of thousands of times, and the shim changes they suggest |
| exe | `exe/findings-placement-marker-crash.md` | Crash when picking up a catalog object in Buy mode (placement marker, 0x4f0335): which function, where the null pointer comes from, the run still needed to decide the cause |
| exe | `exe/teclado-aspyr.md` | How the Aspyr Mac release (1.2.5, SDL 2.0.5) maps macOS keys to the engine's Windows-style key messages, what our host keyboard copies, and the full shortcut table (KEYD) with Mac equivalents |
