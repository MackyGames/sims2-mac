# Análisis del original: The Sims 2 (sims2-mac)

Análisis de solo lectura sobre las copias del usuario:
- **Principal (EA):** *The Sims 2 Ultimate Collection* (`/Volumes/Teban SSD/Bottles/EA App/drive_c/Program Files/EA Games/The Sims 2 Ultimate Collection/Fun with Pets/SP9/TSBin/Sims2EP9.exe`)
- **Base ejecutable limpia (Steam):** *The Sims 2 Legacy Collection* (`/Volumes/Teban SSD/SteamLibrary/steamapps/common/The Sims 2 Legacy Collection/EP9/TSBin/Sims2EP9.exe`, 18,662,696 bytes, compilado `Mon Apr 7 18:39:58 2025`, sin parches de terceros)

---

## 1. Identidad

| Campo | Valor | Evidencia |
|---|---|---|
| Juego y edición | *The Sims 2: Ultimate Collection* (base + todas las expansiones y packs hasta *Mansiones y Jardines* / SP9) | Carpeta de instalación EA (`Double Deluxe`, `University Life`, `Best of Business`, `Seasons`, `Bon Voyage`, `Free Time`, `Apartment Life`, `Fun with Pets/SP9`) |
| Tienda y versión | EA App / Origin (compilado `Sat Oct 11 22:40:47 2008`, PDB `cm-sims2ep004`); referencia Steam *Legacy Collection* (compilado `Mon Apr 7 18:52:50 2025`, PDB `sims2remaster`) | `rabin2 -I` sobre ambos `Sims2EP9.exe` |
| Ejecutable(s) principal(es) | `Fun with Pets/SP9/TSBin/Sims2EP9.exe` (17,316,712 bytes) | `ls -la` y `rabin2 -I` |
| Arquitectura (x86 / x64) | x86 (PE32, 32 bits, i386) | `file` y `rabin2 -I` (`class PE32`, `bits 32`, `machine i386`) |
| Motor | Motor propietario de Maxis (*The Sims 2 Engine*) con D3DX9 y Pixomatic (`PIXO_RST`, `PIXO_2D` en EA 2008) | `rabin2 -S` y `rabin2 -z` |

## 2. CPU (para la recompilación estática)

| Campo | Valor | Evidencia |
|---|---|---|
| Arquitectura y conjunto de instrucciones | x86 32 bits con uso intensivo de **x87** (`fadds`, `fmull`, `fdivl`, `fstpt`, `fldcw`, `fldt`) | `objdump -d --start-address=0x401000 --stop-address=0x420000 Sims2EP9.exe` (EA) |
| Tablas que ayudan a descubrir el código | Relocalizaciones presentes en EA (`relocs: true`), base `0x400000`, `.text` 14.5 MB (`0xdd2000`). Steam tiene `.reloc` (`0xe6200`) y base `0xa0000000` | `rabin2 -I` y `rabin2 -S` |
| Saltos indirectos difíciles | Sin confirmar (pendiente análisis de control de flujo en `.text`) | Pendiente desensamblado completo |
| Código generado en ejecución | Sin confirmar (el juego usa scripts/Lua en Legacy y SimAntics en `.package`, no JIT nativo observado) | `EP9/TSBin/lua` en Legacy; pendiente confirmar en `.text` |
| Protección o empaquetado del ejecutable | **EA (2008):** sección `.ooa` (Origin Online Activation) + importación estática única `core/activation.dll`. `.rdata` no está cifrada. **Steam (2025):** sin `.ooa`, importaciones expuestas | `rabin2 -S` y `rabin2 -l` |
| Hilos y memoria compartida | Usa sincronización Win32 (`CreateEventW`, `WaitForMultipleObjects`, `LockFileEx`), multihilo por confirmar | `rabin2 -i` sobre `Sims2EP9.exe` (Steam) |
| Resultado de la primera prueba estática | `PeImage` (`analyze_pe`) leyó 7 secciones y 407 importaciones en 14 DLLs de `Sims2EP9.exe` limpio (Steam). Al correr `lift_probe` y `objdump -d` al inicio de `.text` (`0x401000` en EA y `0xa0001000` en Steam), ambas copias tienen **`.text` cifrada en disco** (solo 1 coincidencia aleatoria de `55 8B EC` en 14 MB, con bytes inválidos/aleatorios como `aas`, `sahf`, `<unknown>`) | `macky-core/build/lift_probe` y `objdump -d` sobre EA y Steam `Sims2EP9.exe` |
| Vía elegida (estática / híbrida) y por qué | **Híbrida** (justificada según `macky-core/PLAN.md`): tanto `.ooa` (EA) como `.bind` (SteamStub) cifran `.text` en disco y la descifran en memoria al arrancar (`EntryPointVA: 0xa11e1310` en `.bind`). Se requiere ejecutar/descifrar en arranque la primera vez y guardar en disco el código ARM64 traducido para ejecución estática posterior | Evidencia directa en `.text` de ambas copias |

## 3. DLLs que importa

Tabla basada en las importaciones estáticas de `Sims2EP9.exe` (Steam Legacy Collection, sin `.ooa`) y DLLs presentes en ambas instalaciones.

| DLL | De quién | Para qué | Funciones o interfaces que usa |
|---|---|---|---|
| `d3d9.dll` | Windows (DirectX 9) | Renderizado 3D | `Direct3DCreate9` (y D3DX9 enlazado estáticamente con `ID3DXFragmentLinker`) |
| `dsound.dll` | Windows (DirectSound) | Audio 3D y mezcla | `DirectSoundCreate` |
| `winmm.dll` | Windows | Timers y lectura multimedia | `timeGetTime`, `timeBeginPeriod`, `timeEndPeriod`, `mmioOpenA`, `mmioRead`, `mmioSeek`, `mmioDescend`, `mmioAscend`, `mmioGetInfo`, `mmioSetInfo`, `mmioAdvance`, `mmioClose` |
| `avifil32.dll` | Windows | Grabación/lectura de video AVI | `AVIFileInit`, `AVIFileExit`, `AVIFileOpenA`, `AVIFileCreateStreamA`, `AVIStreamSetFormat`, `AVIStreamWrite`, `AVIStreamRelease`, `AVIFileRelease` |
| `msvfw32.dll` | Windows (Video for Windows) | Compresión/descompresión de video | `ICOpen`, `ICClose`, `ICGetInfo`, `ICSendMessage`, `ICSeqCompressFrameStart`, `ICSeqCompressFrame`, `ICSeqCompressFrameEnd`, `ICCompressorFree` |
| `vp6vfw.dll` | Terceros (On2 VP6, incluido en el juego) | Codec de video de cinemáticas/TV | Codec VFW cargado vía `msvfw32.dll` (`University Life/VP6/vp6vfw.dll`, `Best of Business/VP6/vp6vfw.dll`) |
| `ijl15.dll` | Terceros (Intel JPEG Library, incluido en `TSBin`) | Decodificación/codificación JPEG | Presente en `TSBin/ijl15.dll` (ambas versiones) |
| `kernel32.dll` | Windows | Archivos, hilos, memoria, eventos, DLLs | 235 funciones (`CreateFile*`, `VirtualAlloc*`, `WaitForMultipleObjects`, `LockFileEx`, etc.) |
| `user32.dll` | Windows | Ventana, mensajes, entrada, portapapeles, cursores | 85 funciones (`PeekMessageA`, `DispatchMessageA`, `GetKeyState`, `SetCursor`, `CreateIconIndirect`, `MessageBoxA`, etc.) |
| `gdi32.dll` | Windows | Superficies GDI, fuentes, DIBs | 13 funciones (`CreateDIBSection`, `CreateCompatibleBitmap`, `GetDeviceCaps`, `GetDIBits`, `SetDIBits`, etc.) |
| `advapi32.dll` | Windows | Registro de Windows y seguridad | 25 funciones (`RegOpenKeyExA`, `RegQueryValueExA`, `RegSetValueExA`, `RegCreateKeyExA`, `RegCloseKey`, `GetUserNameA`, etc.) |
| `shell32.dll` | Windows | Carpetas de usuario (`Documents`) y shell | 5 funciones (`SHGetFolderPathW`, `SHGetSpecialFolderLocation`, `SHGetPathFromIDListA`, `SHGetMalloc`, `ShellExecuteA`) |
| `ole32.dll` / `oleaut32.dll` | Windows | COM básico y variantes | `CoInitialize`, `CoInitializeEx`, `CoCreateInstance`, `CoUninitialize`, `SysReAllocString`, `VariantCopy` |
| `imm32.dll` | Windows | Entrada de texto IME | 8 funciones (`ImmGetContext`, `ImmReleaseContext`, `ImmGetCompositionStringW`, etc.) |
| `ws2_32.dll` / `iphlpapi.dll` | Windows | Red / sockets | 39 funciones Winsock2 (`WSAStartup`, `socket`, `connect`, `send`, `recv`, `getaddrinfo`) + `GetAdaptersAddresses` |
| `bcrypt.dll` / `crypt32.dll` | Windows | Criptografía | `BCryptOpenAlgorithmProvider`, `BCryptGenRandom`, `CryptProtectData`, `CryptUnprotectData` |
| `version.dll` | Windows | Lectura de versión de archivos | `GetFileVersionInfoSizeA`, `GetFileVersionInfoA`, `VerQueryValueA` |
| `core/activation.dll` / `GDF.dll` | EA / Origin | Activación DRM y metadatos Windows | Único import estático en EA (`core/activation.dll`) |

## 4. Gráficos

| Campo | Valor | Evidencia |
|---|---|---|
| API | **Direct3D 9** (`d3d9.dll`: `Direct3DCreate9`) + **D3DX9** enlazado estáticamente. EA 2008 incluye también secciones `PIXO_RST` / `PIXO_2D` (rasterizador software Pixomatic) | `rabin2 -i`, `rabin2 -z` (`Direct3DCreate9`, `d3d9.dll`), `rabin2 -S` |
| Formato y versión de shaders | Bytecode D3D9 (`vs_1_1`, `vs_2_0`, `vs_2_x`, `vs_3_0`, `ps_2_0`, `ps_2_a`, `ps_2_x`, `ps_3_0`) ensamblado dinámicamente con `ID3DXFragmentLinker` (5.04.00.2904) | `rabin2 -z` en `Sims2EP9.exe` (`ID3DXFragmentLinker::LinkShader`) |
| Dónde están los shaders y cuántos son | Empaquetados dentro de `TSData/Res/Materials/Materials.package` y `TSData/Res/Catalog/Materials/Materials.package` en el juego base y expansiones; conteo exacto pendiente de extraer DBPF | `find` sobre EA y Steam + strings `materials.package`, `shaderSource`, `endShaderSource` |
| Resoluciones y modos de ventana | Configurados por `TSData/Res/CSConfig/Graphics Rules.sgr` y `Video Cards.sgr` | Archivos `.sgr` en `SP9/TSData/Res/CSConfig/` y `EP9/TSData/Res/CSConfig/` |

## 5. Audio, entrada y video

| Campo | Valor | Evidencia |
|---|---|---|
| Audio | **DirectSound** (`DSOUND.dll`: `DirectSoundCreate`) + `WINMM.dll` (`mmio*`). **No usa `mss32.dll`** | `rabin2 -i` y `rabin2 -z` |
| Entrada | Mensajes Win32 (`user32.dll`: `GetKeyState`, `SetCursor`, `PeekMessageA`) + `imm32.dll` (sin `dinput8.dll` en imports) | `rabin2 -i` |
| Video | Video for Windows (`avifil32.dll` + `msvfw32.dll`) con codec **On2 VP6** (`vp6vfw.dll`) | `rabin2 -i` y `find` (`vp6vfw.dll`) |

## 6. Plataforma y cuenta

| Campo | Valor | Evidencia |
|---|---|---|
| Steam | **`steam_api.dll`** (presente e importada en `Sims2EP9.exe` limpio de Steam Legacy Collection) | `rabin2 -l` sobre `Sims2EP9.exe` limpio (Steam) |
| Cuenta de Microsoft / Xbox | Ninguna | `rabin2 -l` |
| Antitrampas o DRM | EA Ultimate Collection usa `.ooa` + `core/activation.dll`. Steam Legacy Collection limpia usa sección `.bind` (SteamStub) | `rabin2 -S` y `rabin2 -l` |
| Red y multijugador | Juego offline; usa `ws2_32.dll`, `wininet.dll` e `iphlpapi.dll` | `rabin2 -i` / `rabin2 -l` |

## 7. Datos y rutas

| Campo | Valor | Evidencia |
|---|---|---|
| Formatos de archivo propios | `.package` (DBPF), `.sgr` (reglas gráficas/tarjetas), `.nlo` (iluminación), `.cheat`, `.xml` | `find` en `TSData/Res/` |
| Dónde guarda partidas | `Documents\EA Games\The Sims 2 Ultimate Collection\` (o `The Sims 2 Legacy\`), resuelto vía `SHGetFolderPathW` | `rabin2 -i` + inspección de prefix |
| Dónde guarda configuración | Registro de Windows (`Software\EA Games\The Sims 2`, `SOFTWARE\EA GAMES\The Sims 2 SE`) y archivos en `Documents` / `CSConfig` | `rabin2 -z` |

## 8. Dependencias y dueño (paso 4 de *Juego nuevo*)

| Dependencia | Dueño | Estado |
|---|---|---|
| Traducción CPU x86 32-bit + **x87** a ARM64 (`x86_recomp`) | `macky-core` | Agregado al PLAN (ampliado con requerimiento x87 de Sims 2) |
| Direct3D 9 → Metal (`render_core`: `IDirect3DDevice9` + `d3d9.dll`) | `macky-core` | Existe en PLAN (`render_core`), agregado a tabla de componentes pedidos |
| Shaders D3D9 bytecode + ensamblado dinámico `ID3DXFragmentLinker` | `macky-core` | Agregado al PLAN (requiere soporte de fragmentos/ensamblado o pre-traducción de `Materials.package`) |
| `win32_shims`: Archivos/VFS, Registro (`advapi32`), Memoria (`VirtualAlloc`), Ventana/Entrada (`user32`, `imm32`), `shell32` | `macky-core` | Existe en PLAN (`win32_shims`), agregado a tabla de componentes pedidos |
| Audio (`dsound.dll` + `winmm.dll` `mmio*`/`timeGetTime`) | `macky-core` | `dsound` existe en PLAN; agregado `winmm` a componentes pedidos |
| Video (`avifil32.dll`, `msvfw32.dll`, codec `vp6vfw.dll`) | `macky-core` | Agregado al PLAN |
| Red mínima (`ws2_32.dll`, `iphlpapi.dll`) y `ole32`/`gdi32`/`version`/`bcrypt` | `macky-core` | Agregado al PLAN |
| Perfil GPU en `Graphics Rules.sgr` / `Video Cards.sgr` y loader de `.package` acumulados | `sims2-mac` | Documentado en `sims2-mac/PLAN.md` |
| Desempaquetado/carga de `.ooa` + `core/activation.dll` en la copia de EA | Abierto | Bloqueante para ejecución directa de `Sims2EP9.exe` de EA (ver Riesgos) |

## 9. Riesgos

1. **Capa `.ooa` / `core/activation.dll` en la copia de EA:** Oculta la tabla de importaciones real de `Sims2EP9.exe` (2008) y bloquea el arranque sin EA App. Debe resolverse cómo se comporta la copia legítima o definir el enfoque técnico en `AGENTS.md` (decisión abierta).
2. **`ID3DXFragmentLinker` en runtime:** A diferencia de juegos con shaders precompilados fijos, *The Sims 2* enlaza fragmentos de shaders (`vs_1_1`..`vs_3_0`, `ps_2_0`..`ps_3_0`) en tiempo de ejecución desde `Materials.package`. El traductor de shaders de `macky-core` debe contemplar cómo extraer/precompilar todas las combinaciones posibles al instalar.
3. **Precisión x87:** El código de simulación/cámara usa intensivamente instrucciones x87; errores de redondeo al traducir a NEON pueden afectar física o animaciones.
