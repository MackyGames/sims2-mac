# data/

Semillas de rendimiento de The Sims 2. Solo metadata sin copyright: hashes y números, nunca bytes del juego, shaders traducidos ni `.dylib`.

| Archivo | Qué es |
|---|---|
| `pso_manifest.tsv` | Claves de pipelines (hashes del bytecode D3D9 original + estado). `CMakeLists.txt` lo copia a `Resources/pso_manifest.tsv` del bundle: el primer arranque de un usuario nuevo ya llega con la lista. |
| `coverage/<sha256>/` | `exec.bin` (bitmap de instrucciones ejecutadas) y `edges.txt` (aristas call/icall/ijmp/ret/br) del exe con ese SHA-256. Alimentan `macky_recomp --coverage`. |
| `exe_sha256.txt` | Exes que el importador acepta. |

Se llenan con los zips de **Ayuda > Enviar datos de rendimiento…**:

```bash
../macky-core/tools/importar_datos_amigos ~/Downloads/zips-amigos --juego sims2-mac          # vista previa
../macky-core/tools/importar_datos_amigos ~/Downloads/zips-amigos --juego sims2-mac --apply  # escribe aquí
```

Detalle y cómo pedirlos: sección *Cómo correrlo* de [`../AGENTS.md`](../AGENTS.md).
