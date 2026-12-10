# data/

Performance seeds for The Sims 2. Only copyright-free metadata: hashes and numbers, never game bytes, translated shaders or `.dylib` files.

| File | What it is |
|---|---|
| `pso_manifest.tsv` | Pipeline keys (hashes of the original D3D9 bytecode + state). `CMakeLists.txt` copies it to the bundle's `Resources/pso_manifest.tsv`: a new user's first launch already arrives with the list. |
| `coverage/<sha256>/` | `exec.bin` (bitmap of executed instructions) and `edges.txt` (call/icall/ijmp/ret/br edges) of the exe with that SHA-256. They feed `macky_recomp --coverage`. |
| `exe_sha256.txt` | Exes the importer accepts. |

They are filled from the zips produced by **Help > Send performance data…**:

```bash
../macky-core/tools/importar_datos_amigos ~/Downloads/zips-amigos --juego sims2-mac          # preview
../macky-core/tools/importar_datos_amigos ~/Downloads/zips-amigos --juego sims2-mac --apply  # writes here
```

Details and how to ask for them: section *How to run it* of [`../AGENTS.md`](../AGENTS.md#how-to-run-it).
