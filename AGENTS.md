# sims2-mac

Primero lee las reglas del org en `../macky-core/AGENTS.md` y el índice de síntomas en `../macky-core/docs/sintomas.md`.

@../macky-core/AGENTS.md

## Estado

Fase 0 completada: análisis inicial del ejecutable en [docs/analisis.md](docs/analisis.md). El plan está en [PLAN.md](PLAN.md). El `Sims2EP9.exe` corre en el intérprete de `macky-core` hasta su ciclo principal y llama `Present` cientos de miles de veces; todavía no se ve nada en pantalla (ver [KANBAN.md](KANBAN.md)).

**Orden acordado:** se trabaja con `~/Downloads/rld-s2mg/Sims2EP9.exe` (emparejado con los datos de EA) hasta que el juego abra y pase todas las pruebas. Ningún mecanismo de DRM se toca antes; después van, en este orden, Steam, EA y SecuROM/chequeo de disco. Si algo falla dentro del código de SecuROM de ese exe, es un bug del intérprete.

## Cómo correrlo

Pendiente.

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
- **SecuROM en el exe `rld-s2mg`:** secciones `Stext`, `Sdata`, `.securom` (0x1e58000, 18 MB). Rutinas como la de diseño de ventanas `0x6fc375` saltan a su máquina virtual con `jmp [0x1eb2520]` y vuelven a direcciones cuyo código estático no coincide con el que se ejecuta.

## Abierto

- **Capa `.ooa` / `core/activation.dll`:** El `Sims2EP9.exe` de EA está envuelto por `.ooa` (Origin Online Activation), que oculta su tabla de importaciones estática. Pendiente definir estrategia para ejecución sin depender de EA App.
- **Body Shop y `.Sims2Pack`:** `TS2BodyShop.exe` y `PackageInstaller.exe` solo vienen en discos originales / *Ultimate Collection* de EA (`Fun with Pets/SP9/CSBin/`); falta definir cómo orientar a usuarios de *Legacy Collection* (Steam) si quieren usar Body Shop, y replicar fielmente la UI de `PackageInstaller` en nativo.
- **Tablero:** [KANBAN.md](KANBAN.md) (`Backlog`, `In progress`, `Done`).
