# sims2-mac

Primero lee las reglas del org en `../AGENTS.md` y el índice de síntomas en `../macky-core/docs/sintomas.md`.

@../AGENTS.md

## Estado

**Pleasantview 3D corriendo en vivo sobre Apple Silicon Metal 4 nativo** (sin Rosetta ni Wine, `draws=1400..4398 gpu=draws cpu=0 fallbacks=0`, pasto verde, calles limpias, agua con reflejos, casas, árboles, audio CoreAudio, toda la UI del barrio y panel de Familias). Compilado contra `macky-core` `bbc4f41` (D3D9 P0 + P1 + Lotes 11-A, 11-B, 12 y 13 + ~100 % cobertura de opcodes x86/x87/SSE/SSE2/SSE3 de `Sims2EP9.exe`), **23/23 `ctest` en verde**, y `sims2_native.dylib` local con **18,782 funciones ARM64** (cobertura de 772,978 instrucciones). Ver pendientes inmediatos en [KANBAN.md](KANBAN.md).

**Orden acordado:** se trabaja con `~/Downloads/rld-s2mg/Sims2EP9.exe` (emparejado con los datos de EA) hasta que el juego abra y pase todas las pruebas. Ningún mecanismo de DRM se toca antes; después van, en este orden, Steam, EA y SecuROM/chequeo de disco. Si algo falla dentro del código de SecuROM de ese exe, es un bug del intérprete.

## Cómo correrlo

```bash
# Compilar, firmar, registrar en LaunchServices y correr tests
cd /Users/eloboguerrero/GitHub/MackyGames/sims2-mac
cmake --build build && codesign --force --deep --sign - build/TheSims2.app && codesign --verify --deep --strict build/TheSims2.app
/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister -f build/TheSims2.app
# Las pruebas de macky-core no entran por defecto; para incluirlas: cmake -S . -B build -DMACKY_BUILD_TOOLS=ON -DMACKY_BUILD_TESTS=ON
ctest --test-dir build --output-on-failure

# Correr en vivo con log capturado
build/TheSims2.app/Contents/MacOS/TheSims2 > /tmp/sims2_live.log 2>&1 &

# Regenerar sims2_native.dylib tras capturar nueva cobertura (corriendo con MACKY_COVERAGE=...)
cmake --build build --target macky_recomp   # los juegos no la compilan por defecto
build/macky_core/macky_recomp ~/Downloads/rld-s2mg/Sims2EP9.exe \
  --coverage "$HOME/Library/Application Support/MackyGames/TheSims2/coverage-rld-s2mg" \
  --lift-section .securom \
  --out "$HOME/Library/Application Support/MackyGames/TheSims2/sims2_native.dylib.new" \
  --work-dir /tmp/macky_recomp && \
  mv "$HOME/Library/Application Support/MackyGames/TheSims2/sims2_native.dylib.new" \
     "$HOME/Library/Application Support/MackyGames/TheSims2/sims2_native.dylib"
```

- **Datos de rendimiento de amigos** (pipelines y cobertura, al estilo NX2Apple: `pso_user.tsv` → `pso_manifest.tsv` por juego). Módulo genérico `macky/diag_export.hpp` de `macky-core`; sin red, el amigo manda el zip él mismo.
  1. **Pídeselo así:** "Abre The Sims 2, juega 15-20 minutos (barrio, casas, construir y comprar, sin tirones raros), ciérralo, vuelve a abrirlo y ve a **Ayuda > Enviar datos de rendimiento…**. Te deja un `.zip` en el Escritorio; mándamelo." El mapa de cobertura solo existe si se corrió con `MACKY_COVERAGE="$HOME/Library/Application Support/MackyGames/TheSims2/coverage-rld-s2mg"` y se escribe al cerrar el juego; los pipelines se guardan siempre.
  2. **El zip** (todo metadata): `info.txt` (SHA-256 del exe, versiones, Mac/GPU/macOS), `pso_user.tsv`, `coverage/exec.bin` + `coverage/edges.txt` y `log.txt` sin rutas personales.
  3. **Import** (a folder with the zips or loose zips; first without `--apply` to see what each friend contributes). The importer needs `macky_pso_seed`, which games do not build by default: build it in `build/` and pass its path.

```bash
cmake --build build --target macky_pso_seed
../macky-core/tools/importar_datos_amigos ~/Downloads/zips-amigos --juego sims2-mac --pso-seed build/macky_core/macky_pso_seed            # preview
../macky-core/tools/importar_datos_amigos ~/Downloads/zips-amigos --juego sims2-mac --pso-seed build/macky_core/macky_pso_seed --apply    # writes data/
git add data && git commit    # on a branch, then a PR; data/pso_manifest.tsv and data/coverage/<sha256>/, never the zip or the log
```

  After a local run, make the zip yourself once the game has closed: `info.txt` (`format=macky-diag-1`, `game=sims2-mac`, `exe_sha256=` from `data/exe_sha256.txt`), `pso_user.tsv` (from `~/Library/Application Support/MackyGames/The Sims 2/shader_cache/`) and `coverage/exec.bin` + `coverage/edges.txt` (from `~/Library/Application Support/MackyGames/TheSims2/coverage-rld-s2mg/`). Import it with the same command.

  El importador rechaza zips con otro exe (`data/exe_sha256.txt`), archivos inesperados, aristas rotas o una cobertura de otro tamaño; descarta las líneas de pipeline corruptas y deduplica. Después recompila el `.app` (CMake copia `data/pso_manifest.tsv` a `Resources/`) y regenera el `.dylib` con `macky_recomp --coverage data/coverage/<sha256>`.

- **Consola de desarrollo** (módulo `macky/dev_console.hpp` de `macky-core`): menú View > "Consola de desarrollo" (⌥⌘D), un panel flotante con estado (corriendo / detenido / posiblemente colgado tras 5 s sin avance), pasos/s, FPS y draws por frame, RAM (RSS), último EIP interpretado, si hay código ARM64 nativo activo y la cola del log (200 líneas, botón copiar). Solo existe con el flag; sin él no hay menú, ni hilos, ni pipes. Se activa con `MACKY_DEV_CONSOLE=1` en el entorno o con `dev_console=1` en `launch.cfg`:

```bash
MACKY_DEV_CONSOLE=1 build/TheSims2.app/Contents/MacOS/TheSims2 > /tmp/sims2_live.log 2>&1 &
```

- **Medir el barrio sin manos:** `MACKY_AUTOCLICK="<s virtuales>:<x>,<y>;..."` hace clic izquierdo en coordenadas del juego cuando el reloj virtual pasa cada tiempo (solo medición), y `MACKY_PERF_LOG=5` imprime cada 5 s de pared pasos/s, Present/s (con `MACKY_DEV_CONSOLE=1`), virtual/pared y % interpretado. Con la ventana de 1552×1008, el selector de barrios aparece hacia t≈88 s: `95:1062,476` pasa a la página de Pleasantview y `100:585,483` lo abre (el barrio dibuja hacia t≈115 s).
- **Guion de pruebas sin manos:** `MACKY_GUION=<archivo>` hace que el juego ejecute un guion (esperar, clic, tecla, captura PNG, salir) y escriba `MACKY_GUION paso N ok|fallo` por paso; se vigila con `../macky-core/tools/macky correr build/TheSims2.app --env MACKY_GUION=$PWD/guiones/abrir_barrio.txt --hasta "MACKY_GUION fin" --fallo "MACKY_GUION .* fallo" --max 300`. Ejemplos en [guiones/](guiones/README.md); formato en `../macky-core/docs/guion.md`. Prefiérelo a `MACKY_AUTOCLICK` para pruebas nuevas.
- **`MessageBoxA/W` del juego** abren un diálogo nativo de macOS (el emulador espera). Para corridas sin interfaz (`--max-steps`, tests) usa `MACKY_MSGBOX=yes|no|ok|cancel|ask` (por defecto `ask`): devuelve ese botón si existe para el `uType`, si no el botón por defecto, y lo registra en stderr. La pregunta de arranque `0x40014` (poco espacio en disco, `0xee8888`) exige `yes` para seguir.
- La configuración local vive en `~/Library/Application Support/MackyGames/TheSims2/launch.cfg` (fuera de git).
- Las partidas y archivos de usuario van directo en `~/Documents/Games/The Sims 2/` vía `macky::ConfigureGameSaveRoot("The Sims 2", "EA Games/The Sims 2")` (con `Keep Downloaded` en iCloud).
- Si cambias el traductor de shaders (`d3d9_shader_translator.cpp`), borra `~/Library/Application Support/MackyGames/The Sims 2/shader_cache` antes de probar para no cargar MSL viejo.
- Para aislar regresiones de Metal 4 vs Metal 3, lanza con `MACKY_GPU_LEGACY=1`.

## Preparando el juego (primera corrida)

`src/prepare_screen.cpp` (`sims2::PrepareGame`, llamado una sola vez desde `main.cpp` tras elegir el exe) usa `macky/prepare.hpp` de `macky-core`: módulo en `~/Library/Application Support/MackyGames/TheSims2/sims2_native.dylib` (+ `.meta`), helper `Contents/Helpers/macky_recomp` (con `--lift-section .securom`) y cobertura `Contents/Resources/coverage/<sha256>/` copiada de `data/coverage/` por CMake (`macky_bundle_recomp`). Primera vez: pantalla "Preparando el juego…" con etapa (código nativo n/N), tiempo estimado y Espacio = "Jugar ya (más lento)"; sin Command Line Tools, explica y con **I** lanza `xcode-select --install`. Con un módulo viejo válido arranca con él y reconstruye detrás (se activa en el próximo arranque). Pipelines n/N aparece en el título de la ventana (corren dentro de `CreateDevice`).
- Un `--native-module <ruta>` o `native_module=` en `launch.cfg` manda y salta la preparación; `--no-prepare` o `MACKY_PREPARE=0` la apagan; `MACKY_RECOMP=<ruta>` apunta a un `macky_recomp` fuera del bundle (desarrollo).
- Un `sims2_native.dylib` hecho a mano (sin `.meta`) se adopta si su ABI y hash de imagen coinciden; nunca se reemplaza sin que cambie exe, ABI, cobertura del bundle o la semilla lo pida.
- Para probarlo sin tocar el módulo del usuario: `HOME` aparte o borrar solo una copia, y correr `build/TheSims2.app` (ver la corrida de validación en el commit).

## Cómo operamos en este repo

- **Diagnóstico antes de editar:** ante cualquier crash o glitch visual, primero lee `/tmp/sims2_live.log` y desensambla la dirección exacta (`objdump -d --x86-asm-syntax=intel --start-address=0x… --stop-address=0x… ~/Downloads/rld-s2mg/Sims2EP9.exe`). Nunca adivines ni parches síntomas.
- **Arreglos por lotes, no de a uno:** si falta un opcode o método COM, barre toda la familia relacionada (p. ej. todo el bloque x87/SSE2 o todas las interfaces D3D9) con tests unitarios para no frenarte una y otra vez.
- **Verificación completa siempre:** después de cada cambio en `macky-core` o `sims2-mac`, compila `TheSims2.app`, firma con `codesign --verify --deep --strict`, corre `ctest --test-dir build --output-on-failure` y commitea solo tus archivos (si otra sesión está trabajando en `macky-core`, nunca toques ni hagas `git add -A` sobre archivos ajenos).
- **Comunicación:** español colombiano directo, sin rodeos ni listas largas; elige el mejor camino técnico y explica en una frase cualquier concepto nuevo. Confirma en una frase antes de borrar archivos del usuario (incluyendo `Thumbnails/` o guardados).

## Qué es de Sims 2 y qué vive en `macky-core`

- **Lector DBPF** (`.package`): `macky::formats::DbpfArchive` (`macky/formats/dbpf.hpp`), con su prueba en el `ctest` de `macky-core`. Aquí solo queda lo propio de Sims 2: la extracción de bloques `shaderSource` (`shader_prep.cpp`) y el mapeo de idiomas (`language.cpp`).
- **Pantalla "Preparando el juego":** `macky::boot_screen::Render` (`macky/boot_screen.hpp`). `src/boot_style.mm` solo aporta el plumbob, el título "The Sims 2" y los colores; los textos los traduce `main.cpp` con `macky::L`.

## Hallazgos

- **Binario principal (EA Ultimate Collection):** `Fun with Pets/SP9/TSBin/Sims2EP9.exe` (PE32 x86, compilado 2008-10-11, base `0x400000`). Usa intensivamente instrucciones **x87**.
- **Audio:** No usa Miles Sound System (`mss32.dll`). Usa `dsound.dll` (`DirectSoundCreate`) + `winmm.dll` (`mmio*`, `timeGetTime`).
- **Gráficos y Shaders:** Direct3D 9 (`Direct3DCreate9`) + D3DX9 estático con `ID3DXFragmentLinker` (`vs_1_1`..`vs_3_0`, `ps_2_0`..`ps_3_0`) que enlaza fragmentos desde `TSData/Res/Materials/Materials.package`.
- **Binario limpio (Steam Legacy Collection):** `EP9/TSBin/Sims2EP9.exe` (PE32 x86, compilado 2025-04-07, base `0xa0000000`, 18.6 MB). Importa `steam_api.dll`, `d3d9.dll`, `dsound.dll`, `winmm.dll`, `wininet.dll`, `avifil32.dll`, `msvfw32.dll` y trae sección `.bind` (SteamStub).
- **Bug de RAM > 4 GB en 32 bits:** En `Graphics Rules.sgr` de Sikarugir habían parcheado `$memory < 1024 -> 4096` porque un Mac de 24 GB desborda `GlobalMemoryStatus` en 32 bits; `win32_shims` reporta 4095 MB (el exe es Large Address Aware, así que la memoria virtual también va en ~4 GB). El parche de Sikarugir también fijaba `freeMemory` en 2048; el script de EP9 de Steam no usa esa variable.
- **Parser de `Graphics Rules.sgr`:** `nGZCommandParser` (`0xcfe520` decide qué comando corre en una rama inactiva; manejadores de `elseif`/`else`/`endif` en `0xd026b0`, `0xd028e0`, `0xd02a20`). Guarda una pila de entradas de 8 bytes en `[[this+0xc]+0xd8]`; el byte `+5` marca "ya hubo else". Separa tokens con el `strspn`/`strcspn` del CRT (`0xe61c60`/`0xe61c10`).
- **`NVCPL.dll`:** `0x1087ad0` carga `NvCplGetDataInt` con `GetProcAddress` y la llama como `__cdecl` (`add esp, 8`). Se responde `FALSE` para que tome la ruta genérica de GPU.
- **Detección de CPU:** `0xeba570` y siguientes prueban `DIV` de 16 bits, el bit AC de EFLAGS y `CPUID`.

- **Hilos GZ:** `0x418365` duerme con `SleepEx(ms, TRUE)` y `0x418528` lo despierta encolando un APC vacío (`0x622aa7` = `ret 4`).
- **Mezclador de audio (hilo SND, `0x10a8831`):** apunta a un tick de 10 ms con `Sleep(ebx - now)` recortado a [1, 200]; con un `Sleep` que adelanta el reloj global se come la CPU.
- **Ventana:** clase registrada en `0x697ba6`, wndproc `0x6973d0` (busca su objeto con `GetWindowLong(GWL_USERDATA)`); el ciclo de mensajes está en `0xee85b0`; en cada tick `0x6948f0` llama `InvalidateRect` + `UpdateWindow` y el juego dibuja en `WM_PAINT`.
- **`_ftol2` de MSVC (`0xe5c948`):** `fistp` de 64 bits + `add ecx,0x7fffffff` / `sbb eax,0` para truncar; depende de que `ADD` con inmediato ponga CF.
- **Memoria de video:** el motor la lee con DxDiag (`CLSID_DxDiagProvider`); sin él, `Graphics Rules.sgr` cae a 32 MB. Se reportan 2047 MB; el motor los redondea y registra `Texture memory: 2048MB`, y guarda `deviceLocalVideoMemorySizeDefault` como `uintProp 2147483648` (sin signo, no desborda). RAM: `Memory: 4096MB`, `Free memory: 3840MB`. Las variables enteras del script viven como floats en `[obj+0x20]` (`textureMemory` = índice 10, lo llena `0x108d372` desde `0x1089700`).
- **UI:** imágenes de `ui.package` → códec YCbCr propio (`0x10b12a0`, tamaño del encabezado en `word [hdr+0x10]`/`[hdr+0x12]`) → página de atlas → `D3DXLoadSurfaceFromMemory` (`0xd89f36`, desde `0x6a3243`) en mosaicos de 256×256 con borde de 1 px.
- **Video del logo de EA:** `TSData/Res/Movies/ealogo_audio.movie` es EA MAD (512×384, 30 fps, audio ADPCM EA R1; ffmpeg lo lee como `eamad`). El reproductor ajusta el cuadro con relación de aspecto en `0x10b3570` hacia `[obj+0xec]`/`[obj+0xf0]`, que fija `0x10b1410` desde el rectángulo de su ventana (`0x5afa46`, ancho = `[w+0xc0]-[w+0xb8]`, método `0x6ef6ec`). La conversión YCbCr→RGB está en `0x10b12a0`; los mosaicos los sube `0x67f9fe` → `0x6a3080` → `D3DXLoadSurfaceFromMemory`.
- **Imágenes de `ui.package`:** el 97 % son TGA de 32 bits sin compresión RLE (1075 de 1096 recursos tipo `0x856DDBAC`), el resto JPEG y BMP. La librería de imágenes de EA (Gimex) trae módulos TGA (`0x75f2ab` valida el encabezado), BMP, JPEG (IJG) y PNG (libpng) enlazados estáticamente.
- **Tamaño de ventana:** el motor toma el área de trabajo del monitor en `0x688190` (parte de 800×600 y luego llama `GetMonitorInfo` por el envoltorio `multimon.h` en `0x687e80`) y centra la ventana en `0x696200`. Si `GetMonitorInfo` falla, usa la estructura sin llenar. Toda la UI hereda el ancho de la ventana raíz (`0x6fc6f4` lo sube al mínimo de 8).
- **Texto tipeado:** wndproc `0x6973d0`; `WM_KEYDOWN/SYSKEYDOWN` → `0x694b10` (evento 5), `WM_KEYUP` → `0x694b90` (evento 6), `WM_CHAR` → `0x697230` (evento 4, byte con signo). El ctor `0x697ad0` guarda en `[ventana+0x90]` el `atol` de `GetLocaleInfoA(LOWORD(GetKeyboardLayout(0)), 0x1004)`; si no es 8 (o 0x10 por `atol` = 0) `0x412273` no convierte y el campo de texto queda vacío. El host manda `WM_CHAR` desde `SDL_TEXTINPUT` en cp1252 (`macky/win32_keyboard.hpp`); el juego no llama a `GetFocus`, solo a `GetActiveWindow` (`0x694980`) y `GetKeyState(VK_MENU)` (`0x6947e0`).
- **Registro `Region` y `The Sims 2 SE`:** `0x10a0ac0` (vtable `0x12df270`) lee `Region` de `HKLM\SOFTWARE\EA GAMES\The Sims 2` y solo reconoce SKUs regionales (`14917`→1, `14917EKRTCCD`→2, `14917SCCD`→3, `EMW-4164`→4, `14917TH`→5, `14917HU`→6, `MXHG8004261`/`MXHG7704637`→7); cualquier otro valor o la falta da 0. La instalación real de la UC (botella EA App) tiene `Region="14726"` (código 0) y se siembra igual. `0xeff200` abre `SOFTWARE\EA GAMES\The Sims 2 SE` para leer `StagingDir`; esa clave no existe en la UC real, así que su falta es correcta y no se siembra.
- **SecuROM en el exe `rld-s2mg`:** secciones `Stext`, `Sdata`, `.securom` (0x1e58000, 18 MB). Rutinas como la de diseño de ventanas `0x6fc375` saltan a su máquina virtual con `jmp [0x1eb2520]` y vuelven a direcciones cuyo código estático no coincide con el que se ejecuta.

## Abierto

- **Capa `.ooa` / `core/activation.dll`:** El `Sims2EP9.exe` de EA está envuelto por `.ooa` (Origin Online Activation), que oculta su tabla de importaciones estática. Pendiente definir estrategia para ejecución sin depender de EA App.
- **Body Shop y `.Sims2Pack`:** `TS2BodyShop.exe` y `PackageInstaller.exe` solo vienen en discos originales / *Ultimate Collection* de EA (`Fun with Pets/SP9/CSBin/`); falta definir cómo orientar a usuarios de *Legacy Collection* (Steam) si quieren usar Body Shop, y replicar fielmente la UI de `PackageInstaller` en nativo.
- **Tablero:** Project [sims2-mac](https://github.com/orgs/MackyGames/projects/3) en GitHub (`Backlog`, `In progress`, `Done`; cada tarea es sub-issue de una épica). Reglas en el `AGENTS.md` raíz.

## Caché compartida y semillas (opt-in)

El sistema vive en `macky-core` (ver su `AGENTS.md` e `infra/cache-worker/README.md`); aquí solo se conecta, en `src/main.cpp`, con `game_id = "sims2-mac"`:

- **Envío apagado por ahora (2026-12-02, decisión de Esteban):** `kDefaultSharedCacheUrl` está vacío. Sin URL no hay diálogo, ni ítem de menú, ni envíos, ni semillas. Los datos se integran a mano con `importar_datos_amigos` al cerrar cada corrida; se retoma cuando los repos suban a GitHub. Para probarlo: `cache_url=https://macky-cache.mackygames.workers.dev` en `~/Library/Application Support/MackyGames/TheSims2/launch.cfg`; `semilla_url=` solo si la semilla viene de otra fuente (por defecto `<cache_url>/v1/seed/sims2-mac/<sha256 del exe>/`).
- **`coverage=1` en `launch.cfg`:** graba la cobertura sin `MACKY_COVERAGE` (en `.../TheSims2/coverage-rld-s2mg`). Las copias de prueba que se reparten a los amigos la llevan encendida.
- **Consentimiento:** diálogo una sola vez ("¿Compartir tu caché de compilación?", botones "Compartir" y "No compartir" sin botón por defecto; Esc = No compartir; tras un No no se vuelve a preguntar), en `cache_compartida.cfg`; reversible en *Ayuda > Compartir caché de compilación*. Se envía solo en salida normal (el juego salió por su menú o se cerró la ventana), nunca tras un crash.
- **Datos que llegan a este repo** con `macky-core/tools/importar_datos_amigos --desde-r2 --juego sims2-mac --apply`: `data/pso_manifest.tsv` y `data/coverage/<sha256>/`. `data/exe_sha256.txt` es la lista permitida del Worker (`scripts/sincronizar_juegos.py`).
- **Semilla firmada:** al abrir baja `version.json` y compañía; si hay cobertura nueva deja `cache_compartida/recompilar.flag` en esa carpeta (gancho `on_seed`; falta conectarlo a la recompilación del `.dylib` en "Preparando el juego": abierto).

## Idiomas (app y juego)

La interfaz propia usa `macky/locale.hpp` (ver `macky-core/AGENTS.md`, "Idiomas de la interfaz propia"): el idioma sale de macOS mapeado a los 22 del juego, o de un selector nativo una sola vez si no hay coincidencia, y el mismo código configura el juego. Tablas del juego (pantalla de arranque y estado, claves `sims2.*`): `locale/<código>.strings`, estado de revisión en `locale/REVIEW.md` (todas por revisar). Prueba: `ctest -R sims2_language`.

- **Idiomas de la instalación (UC de EA, `TSData/Res/Locale/`):** English (archivos base, sin carpeta), UK English, French, German, Italian, Spanish, Dutch, Danish, Swedish, Norwegian, Finnish, Brazilian Portuguese, Portuguese, Polish, Russian, Czech, Hungarian, Japanese, Korean, Simplified Chinese, Traditional Chinese, Thai (22). Cada carpeta trae `UI/ui.package` y `Movies/ealogo_audio.movie`; el texto del juego sale de `UIText.package` de cada idioma. Hebreo y los demás ids del motor no tienen carpeta: no se ofrecen.
- **Cómo elige el idioma el juego** (Ghidra sobre `Sims2EP9.exe` rld-s2mg, sin copiar código): el motor guarda un id 1..0x2c en su objeto de idioma; el nombre de ese id (`0x10c249f`) es la carpeta `Locale\<nombre>` (`%Language%`); el id sale del LCID (`0x10c1c1c` usa `GetUserDefaultLCID`, tabla id → LCID en `0x10c1c32`); y el director de audio (`OnStart`, `0xee3704`) lee el DWORD `Language` de `<clave del producto>\1.0` y lo pasa por la tabla `0x145942c` (índice del instalador → id del motor). El registro real de la instalación en español (`system.reg`, `Wow6432Node\EA GAMES\The Sims 2`) tiene `Language="es_ES"`, `Locale="es_ES"`, y en `...\1.0` `Language=5` (dword) con `LanguageName` = `es_ES` en la base y `Spanish` en Fun with Pets.
- **Mapeo** (`src/language.cpp`, verificado contra esas tablas en `test_language`): código BCP 47 → id del motor → LCID → índice del instalador → carpeta. Ej.: `es` → 6 → `0x040a` → 5 → `Spanish`; `pt-BR` → 35 → `0x0416` → 10; `zh-Hant` → 18 → `0x0404` → 18; `nb` → 10 → `0x0414` → 22 (`Norwegian`); `en-GB` → 2 → `0x0809` → 19 (`UK English`).
- **Cómo se configura al arrancar** (`main.cpp`): tras `SDL_Init` se resuelve el idioma (`macky::locale::Init`), `macky::SetGuestLcid(lcid)` fija el LCID del invitado y `SeedSims2Registry` escribe `Language` y `Locale` (cadenas, `es_ES`...) bajo `HKLM\SOFTWARE\EA GAMES\The Sims 2` y el producto Fun with Pets, y `Language` (dword) + `LanguageName` bajo sus `\1.0`. Inglés conserva exactamente los valores de siempre (`English US`, `en_US`, 1, `English U.S.`). Solo `es_ES` está leído de un registro real; los demás `xx_XX` siguen ese patrón (`no_NO` para noruego es una suposición).
- **Verified live on 2026-12-10 (`guiones/idioma.txt`, `MACKY_LANG=ja|ko|zh-Hans|zh-Hant|th|ru`):** the game's text draws correctly in all six (picker, neighborhood card, neighborhood dialogs; Thai marks and the localized logos included). The code page does not take part: `UIText.package` STR# rows are UTF-8 with the engine's language id per row (ja 15, ru 13, zh-Hans 17, zh-Hant 18, th 19, ko 20), the engine keeps text in UTF-8 internally (`0x410915` returns 8; its own converter `0x411c25` decodes UTF-8/UTF-16 and only code -1 goes through `GetACP`, cached by `0x4108ff`) and draws with its own `.mxf` fonts picked by `Locale/<folder>/UI/Fonts/FontStyle.ini` (no GDI text calls). `GetACP` already follows the guest language since macky-core `572fb30`.
- **Open: typing non-Latin text.** `WM_CHAR` goes to `0x697230`, which gathers bytes until a full character and converts them with the code page `0x697ad0` reads as `atol(GetLocaleInfoA(LOWORD(GetKeyboardLayout(0)), 0x1004))` (again on `WM_INPUTLANGCHANGE`, `0x694d10`); `WM_IME_*` go to `DefWindowProcA` (case table at `0x6978a3+msg`). macky-core answers `GetKeyboardLayout` with `0x04090409` and the host sends `WM_CHAR` in cp1252, so Cyrillic, CJK and Thai typed into a name field become `?`. Fix: the guest language's HKL plus `WM_CHAR` in its ANSI code page (DBCS as two messages).
