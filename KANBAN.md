# The Sims 2 Mac — Kanban Board

## Backlog

- [ ] **Recompilación a ARM64 (meta: jugar con código nativo).** Fases, en orden:
  1. Mapa de cobertura con el intérprete (`MACKY_COVERAGE`): qué instrucciones corren y a dónde van los saltos indirectos. Se acumula entre corridas en `~/Library/Application Support/MackyGames/TheSims2/` (sale del exe, nunca va al repo). **Hecho en uso:** tras logo + intro, 280 mil instrucciones de `.text` (~7 %), 8.556 funciones y 11.533 destinos indirectos.
  2. Descubrimiento estático + mapa de cobertura (`CoverageMap`, `BuildCfg`): **hecho en `x86_lifter`**.
  3. Emisión C++17 para ARM64 (`LiftProgram`, `RuntimePrelude`, x87/SSE2, despacho indirecto + gancho `s.interp`, tests compilados a ARM64 con `-Werror`): **hecho en `x86_lifter`**.
  4. Modo híbrido: conectar `s.interp(s, eip, frame_esp)` real en `x86_hybrid.cpp` para que lo traducido corra nativo y lo faltante caiga al intérprete.
  5. Prueba diferencial: el código traducido contra el intérprete, función por función.
  6. Pantalla "Preparando juego" al instalar.
  El código de SecuROM se traduce tal como corre (bytes en memoria, no los del archivo)
- [ ] Velocidad del intérprete (~80 M pasos/s; 150.000 M pasos toman ~30 min): **no invertir de más en optimizar el intérprete ni meter JIT puro** (prohibido en `macky-core/AGENTS.md`); la solución es la recompilación estática/híbrida a ARM64 usando `MACKY_COVERAGE`
- [ ] Despacho SEH real en `RaiseException` (recorrer `fs:[0]` y llamar a los manejadores) para excepciones C++ `0xE06D7363` que el juego atrapa a propósito
- [ ] Audio en vivo `dsound` Guest x86 -> CoreAudio (hoy los buffers de `DirectSound` hacen staging; falta conectar reproducción real)
- [ ] Integración legítima con Steamworks SDK de macOS (`libsteam_api.dylib`) para *Legacy Collection*
- [ ] Revisar estrategia de arranque para *EA Ultimate Collection* (`.ooa`)
- [ ] Pantalla de carga que muestre el estado real del arranque (hoy se queda fija en "Cargando ejecutable x86 en X86HybridExecutor..."). Debe verse como la del juego: cuadrícula de mosaicos con barra de progreso arriba, donde cada mosaico pierde el tinte morado y queda transparente a medida que avanza la carga (referencia: https://www.youtube.com/watch?v=5g11zBmYVPI). Las imágenes se leen de la instalación del usuario (`ui.package`), no se distribuyen. El progreso sale de hitos reales del intérprete (exe cargado, DLLs, ventana creada, primer `Present`, video del logo) y el texto dice qué está pasando
- [ ] Soporte para Body Shop (`TS2BodyShop.exe`) y réplica nativa en Mac de `PackageInstaller` (`.Sims2Pack`)

## In progress

- [ ] **Probar `TheSims2.app` empaquetado hasta el menú principal** con la ventana Metal en vivo, teclado/ratón SDL (`--skip-intro`) y el nuevo puente D3D9 → Metal GPU; verificar que la UI de `ui.package` aparezca y medir si falta algún estado D3D9 o shader programable
- [ ] Fase 2b del puente D3D9 → Metal: shaders programables (VS/PS de `Materials.package`) en Metal y precompilación de `MTLRenderPipelineState` desde manifiesto (evitar compilar pipelines en caliente)
- [ ] Recompilador ARM64 Fase 4: conectar el respaldo real `s.interp(s, eip, frame_esp)` en `x86_hybrid.cpp` y ajustar `lift_probe` para medir cobertura sin fallback

## Done

- [x] 2026-11-28: **Ventana Metal en vivo + entrada SDL** (`PresentFrameCallback`, reenvío de teclado/ratón hacia la cola Win32, `--skip-intro`); **Puente D3D9 → Metal GPU Fase 2** (pipeline de función fija en `render_core` + `x86_d3d9_bridge.cpp`, texturas BC1/BC2/BC3 nativas en GPU, ring buffers para `DrawPrimitiveUP`, `Clear` recortado al viewport, respaldo automático a `softraster` y 6 tests GPU comparados pixel a pixel); **Recompilador estático/híbrido ARM64 Fases 2–3** (`CoverageMap`, `BuildCfg`, `LiftProgram`, `RuntimePrelude`, despacho indirecto + `s.interp`, tests ARM64 con `-Werror`). Verificado con build completo, firma estricta (`codesign --verify --deep --strict`) y `ctest` (9/9)

- [x] Captura negra: la ventana principal quedaba con ancho basura (`0xfef5310a`) y todo heredaba el mínimo de 8 px. Faltaban `EnumDisplayMonitors` y `EnumDisplayDevicesA`; sin ellas `multimon.h` pasaba a su respaldo, que rechaza el `HMONITOR` de `MonitorFromWindow` y deja sin llenar el `MONITORINFO`. Se implementaron, `SPI_GETWORKAREA` ya llena su `RECT` y el tamaño del escritorio sale de una sola constante. No era SecuROM

- [x] 2026-11-28: APC reales (`QueueUserAPC` + esperas alertables, `CallGuest` para llamar código del juego desde un shim); planificador con `Sleep` por hilo y reloj que solo salta cuando todos duermen (el hilo principal pasó de ~30 % a ~90 % de CPU); administrador de ventanas real (wndproc, `WM_PAINT`, `ShowWindow`, cola de mensajes, temporizadores): **el juego pasó de 2 a más de 500 000 `Present`**; `GetProcAddress` devuelve NULL sin shim; shims de entorno, recursos PE, consola, `mmio*`, `RtlUnwind`, `TrackMouseEvent`; copias de superficies D3D9; rasterizador de referencia por software con captura PNG; pruebas diferenciales contra Rosetta que encontraron y corrigieron errores de flags (ADD con inmediato, desplazamientos, MUL/IMUL, INC/DEC, XADD, RCL/RCR), redondeo x87 por palabra de control y NaN/min/max de SSE; perfilador `MACKY_PROFILE`

- [x] Objeto de audio pisado a los 11.380 M pasos: la causa era que el ejecutor no tenía **flag de paridad** (`JP`/`JNP` nunca saltaban), así que la librería de sonido de EA no liberaba su tabla de objetos al reiniciar el audio y el hilo nuevo llamaba un callback de memoria ya puesta en cero. También: `TerminateThread`/`SuspendThread`/`ResumeThread` reales, ceros en `MEM_DECOMMIT`, `SetFileAttributesA/W`. Después, `lstr*` (A/W) y **MMX entero completo** (~55 operaciones: aritmética con saturación, unpack/pack, corrimientos, `PSHUFW`, `PINSRW`/`PEXTRW`, `PMOVMSKB`, `MOVNTQ`, `MASKMOVQ`). Llega a **150.000 M pasos sin error**; tests de regresión de paridad y MMX ([síntomas](../macky-core/docs/sintomas.md#emulación-x86-x86hybridexecutor))

- [x] Puente COM `IDirect3DDevice9` Fase 1 (`x86_d3d9_bridge.cpp`, 119 métodos + texturas, superficies, buffers, shaders, consultas, state blocks y swap chain con `Lock` por staging) y `Direct3DShaderValidatorCreate9`: el juego hace `CreateDevice`, sondea VRAM, `Reset` y llega a sus primeros `Present`. Además, para llegar a **11.380 M pasos** sin corrupción: secciones críticas y objetos de sincronización reales, TEB/TLS/`LastError` por hilo, heap guest con liberación, memoria guest de 1,75 GB con `mmap`, página nula protegida, reloj virtual determinista, `REPE CMPSW/SCASW`, MMX básico ([síntomas](../macky-core/docs/sintomas.md#emulación-x86-x86hybridexecutor))

- [x] Alcanzado **`IDirect3D9::CreateDevice`** (**239,7 M pasos**, 800×600, `D3DCREATE_SOFTWARE_VERTEXPROCESSING`) en `Sims2EP9.exe`: `MOV r16, imm16`, `PUSH/POP r16`, `PUSHF/POPF` de 16 bits, bits AC/ID en `PUSHFD`/`POPFD` (detección de CPU), `NvCplGetDataInt/SetDataInt` como `__cdecl`, y la causa de que `Graphics Rules.sgr` fallara con `elseif following else`: `BT`/`BTS` con memoria no direccionaban el mapa de bits completo ([síntoma](../macky-core/docs/sintomas.md#emulación-x86-x86hybridexecutor)). Tests con `assert` activo en Release y test de regresión para `BT`/`BTS`

- [x] VFS real (`FindFirstFile`/`FindNextFile`/`FindClose`), Registro de Win32 sembrado en arranque (`SeedSims2Registry`), `GuestModulePath`, prefijos de instalación en `Win32Vfs`, `OpenThreadToken`/`DuplicateToken`/`AccessCheck`/`SID`/`ACL` y `FILETIME` -> eliminó `[x86 MessageBoxA]` y alcanzó el tope de **100,000,000 pasos** ejecutando carga real de packs/`cGZ` en `Sims2EP9.exe` sin fallos de CPU ni imports faltantes

- [x] Puente COM/Win32 Fase 1 en `x86_shims_dx.cpp` y fixes críticos del ejecutor (**18,019,480 pasos** en motor SP9 2008): `RegisterSyntheticTrampoline`, `DirectSoundCreate` (`IDirectSound`, `IDirectSoundBuffer` con staging Lock/Unlock, `IDirectSound3DBuffer`/`3DListener`), `Direct3DCreate9` (`IDirect3D9` con serialización Win32 de 304 bytes para `D3DCAPS9` y 1100 bytes para `D3DADAPTER_IDENTIFIER9`), `CreateWindowExA` + `Monitor*`, `VirtualAlloc` alineado a 64 KB (`0x10000`) para el allocator slab de 2048 B del juego, flags `ADD`/`INC`/`DEC`, `Interlocked*`, `EnumResourceNames*`, `SetThreadExecutionState`, `QueueUserAPC`, `GetProcessMemoryInfo` y opcodes `0x66 0x91..0x97`, `JECXZ`/`LOOP*`, `0x66 0xF7`

- [x] Alcanzado `DirectSoundCreate` (**5,469,469 pasos**) en motor SP9 2008: layout de memoria `LoadPe` para imágenes PE32 grandes (`SizeOfImage > 44 MB`), prefijos/stack de segmento (`0x3E/2E/26/36/65`, `PUSH/POP ES/CS/SS/DS`), `CLC`/`STC`/`CMC`, `0x66 0x0F B6/BE/AF/CMOVcc`, `REPE/REPNE CMPSB/CMPSD/SCASD`, lotes completos de `IMM32`, `SHELL32`, `ole32` GUIDs, `AVIFIL32`, `MSVFW32`, `USER32` (82 funcs), `GDI32` (16 funcs) y `ADVAPI32` Registro conectado a `Win32Registry`

- [x] Cierre limpio de hilos `noreturn` (`kReturnSentinel` respetado en `ExitThread`/`FreeLibraryAndExitThread`), ordinales `OLEAUT32.dll` (`SysAllocString`, `SysFreeString`, `VariantClear`), `WSAAsyncSelect` (`WS2_32#101`) y `DSOUND.dll#1` (`DirectSoundCreate`) -> **33,157,617 pasos** ejecutados en `Sims2EP9.exe` con logs completos de DirtySDK/EADP SDK

- [x] Multihilo cooperativo en `X86HybridExecutor` (`SpawnThread`, `ResumeGuestThread`, `RequestYield`, `CurrentThreadId` con round-robin, `PEB.ProcessParameters`) + ejecución en hilo secundario en `main.cpp` para mantener viva la ventana Metal sin congelarse en negro
- [x] Lote NLS/Locales (`GetUserDefaultLocaleName`, `GetSystemDefaultLocaleName`, `LCIDToLocaleName`, `LocaleNameToLCID`, `GetLocaleInfo*`, `CompareString*`, `GetDateFormat*`, `GetTimeFormat*`), `TryEnterCriticalSection`, `GlobalMemoryStatusEx`, `GetTickCount64`, `AppPolicy*`, `RoInitialize` y opcodes `0x66 0xFF`/`0x66 0x40..0x4F`

- [x] `pe_loader` + `WS2_32`/`WINMM`/`bcrypt`/CryptoAPI/`IPHLPAPI` + VFS extendido: soporte de imports por ordinal (`0x8000XXXX`, mapa WinSock2), lote `WS2_32`/`WSA*`/`getaddrinfo`, `WINMM` (`timeGetTime` monotónico, `time*`, `joy*`, `mci*`), `bcrypt.dll`/`Crypt*`/`IPHLPAPI`, `GetFileAttributesExA/W`, `FindFirstFile*`, `GetFullPathName*`, `GetDiskFreeSpaceEx*` y `GetVolumeInformation*`
- [x] SSE2 enteros/pack y ALU 8-bit: `PADDB/W/D/Q`, `PSUBB/W/D/Q`, `PMULLW/PMULUDQ`, `PCMPGT*`, `PSRL/PSRA/PSLL`, `PACKSSWB/PACKUSWB/PACKSSDW`, `PUNPCK*QDQ`, `PINSRW/PEXTRW`, `ADC/SBB` 8-bit (`0x10/12/14/18/1A/1C`) y `0xFE /0 /1` (`INC/DEC r/m8`)
- [x] `X86HybridExecutor` superó inicialización de Crashpad (`CloseHandle` para handles sintéticos del kernel, `OpenProcess`/`DuplicateHandle`, `InitializeProcThreadAttributeList`, `CreateProcessW/A` -> `ERROR_FILE_NOT_FOUND`, `CreateThread`/`SetThreadDescription`/`SetThreadPriorityBoost`/`RaiseException`, `FormatMessageA/W`, `GlobalAlloc`/`LocalReAlloc`, timers y `VerSetConditionMask`/`VerifyVersionInfo`)
- [x] Soporte x86/SSE2/flags ampliado: `DF` (`CLD`/`STD` + string ops + `PUSHFD`/`POPFD`), `seg_base` en grupo ALU + `0x8F` (`POP r/m32`), `0xC0/D0/D2` (shifts 8-bit), `0x0F A4/A5/AC/AD` (`SHLD`/`SHRD`), `0x66` redundante + `66 0F 1F`, `PSHUFLW`/`PSHUFHW`/`PSHUFD` (`0x70`), `MOVLPS`/`MOVHLPS`/`MOVHPS`/`MOVLHPS`/`UNPCK*PS`/`MINPS`/`MAXPS` y backtrace `[bt]` en fallos de opcode/EIP/ALU
- [x] Soporte PE completo de `TEB.ClientId`, `PEB.LoaderLock`, `TEB.ThreadLocalStoragePointer` (TLS implícito `__declspec(thread)`), `SRWLock`/`InitOnce`, `ADVAPI32` Security/ACL y `NamedPipes`
- [x] Modularizar `X86HybridExecutor` (`x86_shims_kernel.cpp` y `x86_shims_win32_ui.cpp`) para ahorrar tokens y acelerar compilación incremental
- [x] Fase 0: análisis PE completo de *EA Ultimate Collection* (`.ooa`) y *Steam Legacy Collection* (`.bind`, 407 imports)
- [x] `render_core`: backend Metal + `IDirect3D9`/`IDirect3DDevice9` + VRAM 2048 MB + traductor D3D9 ASM->MSL (83 shaders traducidos)
- [x] `win32_shims`: `Win32Vfs` (`~/Documents/Games/The Sims 2`), `Win32System` (RAM acotada a 4095 MB + Registry), `dsound` CoreAudio (7.1/5.1/2.0), `winmm`
- [x] `DbpfArchive` + descompresor RefPack (`0x10FB`) y `ShaderPreparer`
- [x] `ui_overlay.mm` (pantalla de carga estilo Sims 2 + `AppIcon.icns`) y CLI `--exe` en `TheSims2.app`
- [x] `X86HybridExecutor`: atravesó `.bind` completo hasta IPC SteamStub (59.1M pasos) y alcanzó 868k pasos en `.text` (x87 FPU, SSE/SSE2, `VERSION.dll`, `SymInitialize`, `GetVersionExA`)
