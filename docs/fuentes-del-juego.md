# Fuentes del juego: Steam, EA App y disco

Objetivo: que cualquier persona juegue *The Sims 2* en Mac con **su propia copia legal** (Steam *Legacy Collection*, EA App *Ultimate Collection* o discos), sin cracks y sin que nuestra app reemplace la validación de licencia de la tienda. Inventario hecho el 2026-12-01 en modo solo lectura sobre las copias de este Mac (nada se copió, nada se lanzó: ni el juego, ni Steam, ni EA App). Aquí no hay bytes del juego: solo rutas, tamaños, direcciones y hashes.

Orden acordado (`AGENTS.md`): primero Steam, luego EA, luego disco.

## 1. Inventario por fuente

### Hashes (SHA-256 del archivo completo)

| Archivo | Tamaño | SHA-256 |
|---|---|---|
| Steam `EP9/TSBin/Sims2EP9.exe` | 18.662.696 | `24041f834e979cc088714713c3207540ff9093f51ff126450a4f7989432156b6` |
| Steam `EP9/TSBin/steam_api.dll` | 265.064 | `8d36de57cc6436f4e82ee672023f17a7f83a7a55af558582c2c139f83fb33ed0` |
| Steam `EP9/TSBin/crashpad_handler.exe` | 636.248 | `c750c5f545dc61adc5411cb08b964c6b64f18afaff82803436388b8688b95a6f` |
| Steam `EP9/TSBin/ijl15.dll` | 352.256 | `41d37bfb0a39017497e0aa373dc01f71ac9c5046c75f7cd269bee52112a5f3a1` |
| UC `Fun with Pets/SP9/TSBin/Sims2EP9.exe` | 17.316.712 | `c5b88af39a93d360e6b197368a64e06cd066fffbbff50c6a9797228174f9cb4d` |
| UC `…/TSBin/Core/Activation.dll` | 886.160 | `4824b79b12261b748de4c4e34f69a4c71dacfa877f1df19a938486ecf3aba5a7` |
| UC `…/TSBin/Core/Activation64.dll` | | `4527b3ca38c0010047252bb548fbb14e819374828d8fff12ce0bf52350647a1a` |
| UC `…/TSBin/Core/ActivationUI.exe` | | `214e21d567508777b5dbc7246e0237cf3046285d5bf900d8ea62c5bc23101d6f` |
| UC `…/TSBin/GDF.dll` | | `05997a8245383bcd94fd6e9920b784ea91698c4d6b137fda823ccd5252d9cd29` |
| Desarrollo `~/Downloads/rld-s2mg/Sims2EP9.exe` | 46.208.224 | `94ca5098cc5d715d883304e6850d4ab043c47cc4c142dbfa85f82edb37d44cb0` |

La tabla de exes conocidos vive en código como metadata (`sims2::KnownExes()`, `src/sources.cpp`).

### Steam: *The Sims 2 Legacy Collection* (app 3314070)

- **Dónde:** el cliente de Steam para Mac la lista en `~/Library/Application Support/Steam/steamapps/libraryfolders.vdf` (biblioteca `/Volumes/Teban SSD/SteamLibrary`); `appmanifest_3314070.acf`: `installdir` = `The Sims 2 Legacy Collection`, `buildid` 18015495, depot 3314071, `StateFlags` 4. Se instaló con el cliente de Mac (corre con NotProton/CrossOver como referencia).
- **Layout:** `Base/`, `EP1`…`EP9/`, `SP1`, `SP2`, `SP4`…`SP7/` (solo `TSData`), `Support/`, `install/VP6/`. Un solo ejecutable: `EP9/TSBin/Sims2EP9.exe` (+ `steam_api.dll`, `crashpad_handler.exe`, `ijl15.dll`).
- **Exe:** PE32 i386 compilado 2025-04-07 (PDB `sims2remaster`), base `0xa0000000`, `SizeOfImage` `0x120f000`, Large Address Aware, `DYNAMIC_BASE` + `.reloc`, firmado. Secciones `.text .rdata .data LBMPEG_D .rsrc .reloc .bind`; entry `0xa11e1310` en `.bind`.
- **Protección: SteamStub 3.x x86.** El entry tiene el patrón de la variante 3.1 que documenta Steamless (`call $+5; push eax..ebp; mov eax,[esp+1c]; sub eax,5; mov ecx,esp; and esp,-10h`). `.text` está cifrada en disco; el stub trae cifrado su módulo DRM (`steamdrmp.dll`, export `_steam@12`).
- **`steam_api.dll`:** PE32 base `0x3b400000`, 2024-06-18 (SDK con `SteamInternal_SteamAPI_Init`, ≥ 1.59). El exe le importa 8 funciones: `SteamAPI_RunCallbacks`, `SteamAPI_RegisterCallback`, `SteamAPI_UnregisterCallback`, `SteamInternal_ContextInit`, `SteamInternal_FindOrCreateUserInterface`, `SteamInternal_SteamAPI_Init`, `SteamAPI_Shutdown`, `SteamAPI_GetHSteamUser`. Interfaces que nombra: `SteamClient017/021`, `SteamUser023`, `SteamFriends017`, `SteamUtils010`, `STEAMAPPS_INTERFACE_VERSION008`, `SteamInput006`, `SteamController008`, matchmaking/networking. Busca el cliente en `HKCU\Software\Valve\Steam\ActiveProcess` → `SteamClientDll` (`steamclient.dll`).
- **¿Datos iguales a la UC?** `Base/TSData`: mismos 1.332 archivos con el mismo tamaño (solo cambia `Graphics Rules.sgr`, que en la copia de la UC parcheó Sikarugir) y hash idéntico en las muestras (`objects.package`, `Sims07.package`, `ui.package`). **`EP9/TSData` no es igual** al `Fun with Pets/SP9/TSData` de la UC: 28 archivos cambian de tamaño (entre ellos `ui.package` y `Materials.package`) y hay uno nuevo (`Res/Config/SaveFileCriteria.xml`). Conclusión: la Legacy es la UC con cambios del remaster en EP9 y un exe nuevo; **cada copia corre con su propio exe**, no se mezclan exes y datos de fuentes distintas.

**Qué hace el SteamStub hoy en nuestro emulador** (test `sims2_steam_boot` con `SIMS2_STEAM_BOOT_FULL=1`, sin ventana, 1.709 M pasos, ~35 s):

1. Carga en su base preferida `0xa0000000` sin relocalizar (la ventana de memoria va de `0x9fc00000` al tope de 4 GB).
2. `GetModuleHandleA("kernel32.dll")` + `LoadLibraryA("msvcrt.dll")` + `calloc`/`free`/`vsprintf`; descifra `steamdrmp.dll` y lo mapea a mano en `0x10000000` (`VirtualAlloc 0x2d000`), resolviendo sus ~95 imports de kernel32/advapi32/shell32 (llega a ~59,1 M pasos).
3. `steamdrmp.dll`: `IsDebuggerPresent`, `NtSetInformationThread(…, 0x11 ThreadHideFromDebugger)`, lee su propio exe completo (18,6 MB) y lo verifica (~1.650 M pasos de cálculo).
4. Su `steam_api` embebido busca `HKCU\Software\Valve\Steam\ActiveProcess` (no existe), `GetModuleHandleA("steamclient.dll")`, `OpenProcess`/`GetExitCodeProcess` del pid de Steam, imprime `[S_API] SteamAPI_Init(): Could not determine Steam client install directory.`, busca `steam_appid.txt` en el directorio actual, lee `HKLM\Software\Valve\Steam` y, sin cliente, hace `ShellExecuteA("open", "steam://run/3314070//")` y `TerminateProcess(…, 0x35)`. Es lo mismo que hace Windows sin Steam abierto.

Faltaban, y quedaron como familias en `macky-core` (`52bda6f`): `msvcrt` `sprintf`/`vsprintf`/`_snprintf`/`_vsnprintf`/`*_s`/`_scprintf` (sin `vsprintf` el stub cae en `int3` en `0xa11e33e2`), `FlushInstructionCache` (sin él: `Application load error B:0000065559`), consola (`WriteConsole*`, `ReadConsole*`, `GetConsole*CP`), `InterlockedFlushSList` y familia, `ShellExecuteW` (no lanza nada, responde `SE_ERR_NOASSOC` y lo registra).

**Lo que falta para pasar el stub con la licencia real** (en orden):

1. **Frontera `steamclient.dll` del invitado** (decisión de `macky-core/docs/steam-referentes.md` §0.1, ahora con evidencia nueva): el módulo DRM no usa el `steam_api.dll` de la carpeta, trae el suyo embebido y carga `steamclient.dll` por el registro. Así que reemplazar solo las 8 funciones de `steam_api.dll` no basta: hay que exponer al invitado un `steamclient.dll` (exports `CreateInterface`, `Steam_BGetCallback`, `Steam_FreeLastCallback`, `Steam_GetAPICallResult`, …) con thunks `__thiscall` x86 hacia `steamclient.dylib` arm64 del cliente de Mac vía `steam_bridge`. Sirve igual al DRM y al `steam_api.dll` original, que correría traducido sin cambios.
2. **Cargador de DLL PE del invitado** en `X86HybridExecutor`: hoy `LoadLibrary` solo devuelve handles de módulos con shims; para correr el `steam_api.dll` real (import estático del exe) hace falta mapear un PE32 de disco, relocalizarlo, resolver sus imports y llamar `DllMain`. El mismo cargador lo necesita EA (`Activation.dll`).
3. **Registro y entorno como `steam_helper`/`steam-shim`** (KB `steam/launch-integration`): `ActiveProcess\pid` (un pid que `OpenProcess`/`GetExitCodeProcess` vean vivo), `ActiveProcess\SteamClientDll` → la ruta guest de nuestro `steamclient.dll`, `SteamPath`, `HKLM\Software\Valve\Steam\InstallPath`, `SteamAppId=3314070`. Solo las claves que el desensamblado muestre leídas.
4. **Handshake SteamStub** si aparece después del chequeo: semáforos `STEAM_DIPC_CONSUME`/`SREAM_DIPC_PRODUCE` y evento `STEAM_START_ACK_EVENT*` respondidos por un hilo host, como `steam_drm_thread` de Proton. Aún no se observó porque el stub termina antes.
5. **Fidelidad de `GetModuleHandle`:** hoy `GetModuleHandleA("steamclient.dll")` devuelve `0x7e000000` (base de sistema compartida) aunque no esté cargado, y `GetModuleFileNameW` de ese handle da la ruta del exe. En Windows sería `NULL`. El DRM lo pregunta en `0x100043e4`; corregirlo puede afectar a la ruta de la UC/rld, así que va con su propia prueba.
6. Con todo lo anterior el stub descifra `.text` en memoria y salta al OEP. **Desde ahí es otro juego binario:** el exe de 2025 no comparte direcciones con el de 2008; todos los hallazgos por dirección de `AGENTS.md` y el mapa de cobertura `coverage-rld-s2mg` son del exe de 2008. La caché ya es por SHA-256 de exe, así que el de Steam arranca su propio mapa y su propia semilla.

**Legal/ético:** es el modelo de Proton: el cliente de Steam del usuario (abierto y con sesión) valida que la cuenta tenga la app; nosotros solo traducimos llamadas. `steam_bridge` ya exige `BIsSubscribedApp` y no tiene modo offline ni propiedad simulada. No se descifra `.text` fuera del propio stub, no se guarda un exe "desprotegido" y no se usa Steamless. Abierto para Esteban: la caché local ARM64 (`.dylib`) se genera desde `.text` ya descifrada en memoria; queda solo en el Mac del usuario como hoy, pero conviene confirmarlo explícitamente.

**Esfuerzo:** alto pero reutilizable (los puntos 1-3 son infraestructura que también usa AoM y cualquier juego de Steam). Del orden de 2-3 lotes grandes en `macky-core` + 1 en `sims2-mac` (mapa de cobertura del exe 2025).

### EA App: *The Sims 2 Ultimate Collection*

- **Dónde:** la EA App solo existe para Windows; aquí está en una botella de Wine (`/Volumes/Teban SSD/Bottles/EA App/drive_c/Program Files/EA Games/The Sims 2 Ultimate Collection`). Layout por producto: `Double Deluxe/{Base,EP2,SP4}`, `Fun with Pets/{EP4,SP1,SP9,Support}`, `University Life`, `Best of Business`, `Seasons`, `Bon Voyage`, `Free Time`, `Apartment Life`, `Glamour Life Stuff`, `__Installer`. Trae `CSBin/TS2BodyShop.exe` y `PackageInstaller.exe` (la Legacy no).
- **Exe:** PE32 2008-10-11 (PDB `cm-sims2ep004`), base `0x400000`, secciones `.text .rdata .data PIXO_RST PIXO_2D STLPORT_ LBMPEG_D .rsrc .ooa`; entry `0x14c8000` en `.ooa`; **un solo import:** `Core/Activation.dll` ordinal 100. `.text` cifrada en disco.
- **`Activation.dll`:** PE32 2017-05-25, base `0x10000000`, firmado por Electronic Arts, OpenSSL enlazado, cadenas "EA DRM Helper", "No License", `Origin\Logs\`; importa `crypt32`, `wintrust`, `msvcp120`/`msvcr120`, `kernel32`, `user32`, `advapi32`, `shell32`, `shlwapi`. Junto a él: `Activation64.dll`, `ActivationUI.exe` (Qt 4).
- **Qué hace al arrancar** (conocimiento público de OOA, **a confirmar en el desensamblado**): `.ooa` llama `Activation.dll#100`, que pide al cliente (Origin/EA App) una licencia ligada a la cuenta y a la máquina, la guarda en caché local y con ella descifra `.text` en memoria. Sin cliente o sin licencia muestra el error de activación.
- **Dato útil:** el exe de la UC y el de disco (`rld-s2mg`) tienen **la misma fecha de compilación** (`Sat Oct 11 22:40:47 2008`) y las mismas secciones de datos; el de disco envuelve con SecuROM (`Stext … .securom`) y el de la UC con `.ooa`. Hipótesis a verificar: la `.text` descifrada de la UC es el mismo código que el de disco, y entonces el mapa de cobertura y el `.dylib` que ya tenemos se reutilizan por hash del código (no del archivo).
- **Cómo lo hacen otros:** CrossOver/Wine corre la EA App dentro de la botella y el juego valida contra ella. No conozco un método legítimo sin la EA App.
- **Qué nos falta:** cargador de DLL PE (mismo que Steam) para `Activation.dll` y su CRT (`msvcp120`/`msvcr120` del vcredist que trae `__Installer/vc`), shims de `crypt32`/`wintrust`, y el canal hacia una EA App que corra en la botella del usuario (si es TCP local, cruza de proceso a proceso con nuestros shims de WinSock; **por confirmar** puerto y protocolo).
- **Legal/ético:** igual que Steam si la licencia la valida la EA App del usuario. Simular la respuesta de licencia sería un crack: no se hace.
- **Esfuerzo:** alto y con riesgo (protocolo de EA sin documentar, cambia con versiones de la EA App). Va después de Steam.

### Discos (y sus imágenes)

- **Sin disco en este Mac:** no hay inventario directo. Fuentes públicas, **por confirmar con cada disco**: el juego base y las primeras expansiones usan SafeDisc y las de 2007-2008 SecuROM 7.x con chequeo de disco. Windows 10 ya no carga el driver de SafeDisc (`secdrv.sys`), así que muchos discos no arrancan ni en Windows moderno.
- **Exe de desarrollo `rld-s2mg`:** es el exe de disco de *Mansión y Jardín* (SP9, 2008) con secciones SecuROM (`Stext Sitext Srdata Sdata Sidata .securom`), base `0x400000`, emparejado con los datos de la UC. Es lo que corre hoy a ~60 FPS. **No es una fuente para usuarios**: está marcado en `KnownExes()` como "no soportada" y no se debe ofrecer en el onboarding ni en la caché compartida.
- **Qué pediría un disco:** SecuROM 7 lee el disco físico por SCSI pass-through (`DeviceIoControl`) y mide características que una ISO no conserva. Correrlo fiel exigiría pasar comandos SCSI a una unidad óptica real del Mac (IOKit). Esfuerzo muy alto; una ISO sola no sirve.
- **Uso realista del disco:** fuente de **datos** (instalar `TSData` desde los `.cab` del disco del usuario) más un exe de una fuente que valide licencia. Decisión abierta para Esteban.

## 2. Diseño de detección y onboarding

**Hecho en este tramo:**

- `macky-core` `macky/game_sources.hpp` (genérico, sin datos de juegos): KeyValues de Valve, `SteamLibraries`/`FindSteamApp` (todas las bibliotecas del cliente de Mac, también discos externos), `FindBottleDriveCs`/`FindInBottles` (CrossOver, Whisky, Sikarugir/Wineskin, `~/.wine`, `/Volumes/*/Bottles`), `FindMountedVolumesWith` (discos/imágenes montados), `InspectExe` (SHA-256 + protección por secciones). Solo lee.
- `sims2-mac` `sims2/sources.hpp`: `DetectInstalls()` con el app id 3314070, las rutas de la UC dentro de `Program Files[ (x86)]/{EA,Origin} Games` y discos con `autorun.inf` que nombra el juego; `KnownExes()` por SHA-256. `main.cpp` ya no tiene rutas de este Mac: `DetectUserGameRoot()` y `DetectExeCandidates()` usan la detección (mismo orden que antes: `SIMS2_GAME_DIR`, EA, Steam).

**Flujo propuesto (Paso 5 del Kanban):**

1. Al abrir sin `launch.cfg`: `DetectInstalls()` + `InspectExe` en segundo plano (el SHA-256 del exe se calcula una vez y se guarda con la elección).
2. Una sola fuente soportada: se usa sin preguntar. Varias: selector nativo con cada copia ("Steam · Legacy Collection", "EA App · Ultimate Collection", "Disco"), recordado en `~/Library/Application Support/MackyGames/TheSims2/launch.cfg` (`exe=`, `fuente=`). Ninguna: pantalla que explica las tres fuentes y deja elegir una carpeta.
3. Por fuente, antes de jugar: Steam → cliente de Mac abierto con sesión (si no, mensaje y botón "Abrir Steam"; nunca se lanza el `steam://run` del stub, que abriría la versión Windows). EA → botella con EA App detectada. Disco → hoy "no soportado todavía" con el porqué.
4. **"Preparando el juego"** (rama `preparar-juego`) recibe solo `exe_sha256` + rutas: busca semilla/cobertura por ese hash (`data/exe_sha256.txt`, URL de semillas ya por hash) y genera el `.dylib`. Para Steam/EA el código real existe solo después del descifrado en memoria: la preparación corre después del primer arranque validado (o con cobertura capturada en esa corrida), no antes. La caché compartida ya separa por exe; el exe de desarrollo nunca debe subir datos como si fuera una fuente.
5. Rutas en Windows: `SetGuestModulePath` y `SeedSims2Registry` ya distinguen layout UC/Legacy (`Install::uc_layout`, `guest_exe_path`).

## 3. Plan en orden

1. **(Hecho)** Detección genérica + catálogo de Sims 2 + test de arranque del SteamStub sin ventana (`sims2_steam_boot`, `game_sources`).
2. Cargador de DLL PE32 del invitado en `X86HybridExecutor` (mapear, relocalizar, imports, `DllMain`, `GetProcAddress` por export real) con pruebas sintéticas.
3. `steamclient.dll` del invitado sobre `steam_bridge`: exports + thunks `__thiscall` generados para las interfaces que piden el DRM y `steam_api.dll` (lista arriba), conversión de callbacks por (id, tamaño).
4. Registro/entorno estilo `steam_helper` + hilo del handshake `STEAM_DIPC_*`, solo con las claves que el desensamblado del DRM confirme.
5. `GetModuleHandle` fiel para módulos no cargados (con prueba de que la UC/rld siguen igual).
6. Prueba en la app: Steam de Mac abierto con la cuenta del usuario → `.text` descifrada → OEP → cobertura nueva del exe 2025 → semilla.
7. Onboarding (Paso 5) con selector y mensajes por fuente.
8. EA App: confirmar en el desensamblado de `Activation.dll` el canal hacia la EA App; reusar el cargador de DLL.
9. Discos: decidir con Esteban (datos desde disco + exe de otra fuente, o SCSI pass-through real).

## 4. Cómo se probó

- `ctest` en el worktree `fuentes-juego` (macky-core `52bda6f` + sims2-mac): 40/40 en verde; `TheSims2.app` compila y pasa `codesign --verify --deep --strict`.
- `test_game_sources` (macky-core): VDF nuevo/viejo, appmanifest, botellas, volúmenes, `InspectExe` sobre PE sintéticos (SteamStub, OOA, SecuROM, SafeDisc, sin protección) y el formateador `printf` de msvcrt.
- `test_steam_boot` (sims2-mac): detecta las copias del Mac, verifica protección/base/imports de cada exe y corre 62 M pasos del SteamStub real (dentro de `steamdrmp.dll`, ~6 s). Con `SIMS2_STEAM_BOOT_FULL=1` corre el stub completo y comprueba `steam://run/3314070//` + salida. Sin copia de Steam devuelve 77 (omitido). No escribe caché de código ni abre diálogos.
