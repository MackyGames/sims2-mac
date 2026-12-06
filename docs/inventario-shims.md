# Inventario de shims Win32/COM de Sims2EP9.exe (rld-s2mg)

Fecha: 2026-12-02. Solo lectura: no se editó código, no se commiteó y no se lanzó el juego.

- **Código evaluado:** integ-s2e `4022351` (worktree `preparar`) + `shims-lote-s2` `553e293` con su árbol de trabajo sin commitear (worktree `shims`) para `win32_vfs.cpp`, `x86_shims_kernel.cpp` y `x86_shims_win32_wnd.cpp`. Las líneas de esos tres archivos son las de `shims`; las demás, las de `preparar`. Con registros repetidos manda el último (orden de `x86_hybrid.cpp:1157-1169`).
- **¿Corre?:** `sí (n/m)` = n de los m sitios de llamada (`call/jmp/push/mov [IAT]`, búsqueda de bytes en todo el PE) están en la cobertura (OR de la local y la sembrada). Un `mov reg,[IAT]` cubierto cuenta como que corre. Las secciones SecuROM no tienen sitios IAT propios. `no` no prueba que nunca corra: la cobertura no incluye todo el juego.
- **Clases:** FIEL / PARCIAL / STUB según el encargo. "FIEL" es para los argumentos que usa el juego, no para toda la API.
- **Prioridad:** A = afecta jugar o guardar (o un camino que ya corre); B = camino posible; C = irrelevante en Mac o no usada; — = FIEL.
- Teclado, cursor y volumen quedan fuera de los lotes (otras ramas activas) pero se clasifican. Nada de SecuROM se toca.
- "Confirmado" = desensamblado y cobertura; lo demás es análisis del código y de la API documentada.

## Resumen

| Grupo | FIEL | PARCIAL | STUB | Total |
|---|---|---|---|---|
| Importaciones estáticas | 146 | 94 | 141 | 381 |
| GetProcAddress con shim | 17 | 21 | 6 | (+11 filas sin shim, NULL a propósito) |
| COM (interfaces) | 4 | 5 | 3 | 12 |

Prioridades de las estáticas: A 13, B 121, C 101; resto FIEL. GetProcAddress A: 5.

### Lo más importante (A), confirmado

1. **`Fls*` es global, no por hilo** (`x86_shims_kernel.cpp:1119-1135`). El CRT estático del juego elige Fls si existe (`0xe63be8`) y guarda ahí `_tiddata`: todos los hilos comparten errno, excepción en curso, strtok y locale; al terminar un hilo se libera el puntero de los demás. `_getptd` es lo más llamado (70 M por sesión). El TEB ya tiene `TlsSlots` por hilo: basta usarlo y llamar al callback al morir el hilo.
2. **Fechas de archivo falsas** (`FileTimeToSystemTime` fijo en 2026-01-01, `FileTimeToLocalFileTime` sin zona). El juego lee fechas por `_stat` (`0x10afcf5`, corre por `0x41f0b7` → `0x73d8b0`) y las compara con la guardada en `0x73ff80`: un paquete, miniatura o instantánea cambiado nunca parece cambiado. `GetVolumeInformationA` ya responde NTFS y el mtime de `FindFirstFile` es real.
3. **El idioma no se instala en el CRT** (`EnumSystemLocalesA` no llama al callback): `setlocale` del juego (`0x10c61d4`, en cada arranque) falla y quedan en "C" el orden, la moneda, los números y las fechas. Para arreglarlo van juntos `GetLocaleInfoA/W`, `IsValidLocale`, `CompareString*`, `GetDateFormatA`/`GetTimeFormatA`. Ojo: con LC_NUMERIC en español `%f` escribe coma, igual que en Windows; D3DX lo protege guardando y restaurando el locale (`0xd96f00`).
4. **`GetFileType` siempre CHAR**: STLport (`0xe56560`) cree que ningún archivo es regular (sin mapeo, tamaño e `in_avail` 0). Al corregirlo se activa el camino de `CreateFileMapping`/`MapViewOfFile` de `shims-lote-s2`: integrar esa rama primero.
5. **`FlushFileBuffers` no vacía** el búfer stdio del VFS (`0x41e6eb`, corre): pérdida de guardado si el juego muere.
6. **`MoveWindow` no manda `WM_SIZE`/`WM_MOVE`** (corre en `0x695391`; el wndproc `0x6973d0` los maneja). Afecta el cambio de resolución.
7. **`TrackMouseEvent` nunca manda `WM_MOUSELEAVE`** (corre en `0x694fbe`; el manejador `0x695450` está en 0 en la cobertura): el juego no se entera de que el puntero salió de la ventana.
8. **`SystemParametersInfoA`** no llena la rueda del ratón (`SPI_GETWHEELSCROLLLINES`): el juego usa 1 línea en vez de 3.


## 1. Importaciones estáticas (381)

### ADVAPI32.dll (21)

| Función | Clase | Qué falta | ¿Corre? | Subsistema | Shim | Prio |
|---|---|---|---|---|---|---|
| AccessCheck | STUB | Siempre concede; correcto para el juego (admin = sí) y sin modelo de seguridad en Mac | sí (1/1) | arranque: ¿es administrador? (0xee2605) | x86_shims_win32_ui.cpp:653 | C |
| AddAccessAllowedAce | STUB | TRUE sin escribir la ACE; solo alimenta AccessCheck | sí (1/1) | arranque: ¿es administrador? | x86_shims_win32_ui.cpp:706 | C |
| AllocateAndInitializeSid | PARCIAL | Reserva 32 bytes sin llenar el SID; solo alimenta AccessCheck | sí (1/1) | arranque: ¿es administrador? | x86_shims_win32_ui.cpp:685 | C |
| DuplicateToken | STUB | Handle fijo 0x403 | sí (1/1) | arranque: ¿es administrador? | x86_shims_win32_ui.cpp:638 | C |
| FreeSid | STUB | No libera (fuga de 32 bytes, una vez) | sí (1/1) | arranque: ¿es administrador? | x86_shims_win32_ui.cpp:692 | C |
| GetLengthSid | STUB | Constante 12 | sí (1/1) | arranque: ¿es administrador? | x86_shims_win32_ui.cpp:695 | C |
| GetUserNameA | PARCIAL | "macky" fijo; no revisa el tamaño ni da ERROR_INSUFFICIENT_BUFFER (el juego pasa 512) | sí (1/1) | identidad (0xeb8bab) | x86_shims_win32_ui.cpp:2189 | C |
| InitializeAcl | STUB | TRUE sin escribir la ACL | sí (1/1) | arranque: ¿es administrador? | x86_shims_win32_ui.cpp:701 | C |
| InitializeSecurityDescriptor | STUB | TRUE sin escribir el descriptor | sí (1/1) | arranque: ¿es administrador? | x86_shims_win32_ui.cpp:614 | C |
| IsValidSecurityDescriptor | STUB | Siempre TRUE | sí (1/1) | arranque: ¿es administrador? | x86_shims_win32_ui.cpp:698 | C |
| OpenProcessToken | STUB | Handle fijo 0x401 | no (0/1) | arranque: ¿es administrador? | x86_shims_win32_ui.cpp:624 | C |
| OpenThreadToken | STUB | Handle fijo 0x402 (en Windows un hilo sin suplantación da ERROR_NO_TOKEN y el juego cae a OpenProcessToken; el resultado final es el mismo) | sí (1/1) | arranque: ¿es administrador? | x86_shims_win32_ui.cpp:631 | C |
| RegCloseKey | FIEL | — | sí (8/18) | registro | x86_shims_win32_ui.cpp:2162 | — |
| RegCreateKeyExA | PARCIAL | HKCR no persiste entre sesiones (HKCU sí); irrelevante en Mac | sí (3/4) | registro (asociación de .Sims2Pack bajo HKCR; HKCU sin correr) | x86_shims_win32_ui.cpp:2038 | C |
| RegOpenKeyA | FIEL | — | sí (1/2) | registro | x86_shims_win32_ui.cpp:2029 | — |
| RegOpenKeyExA | FIEL | — | sí (9/11) | registro | x86_shims_win32_ui.cpp:2009 | — |
| RegQueryValueExA | FIEL | — | sí (7/16) | registro | x86_shims_win32_ui.cpp:2083 | — |
| RegSetValueExA | PARCIAL | Trunca en silencio sobre 64 KB; el juego escribe valores cortos | sí (1/3) | registro | x86_shims_win32_ui.cpp:2134 | C |
| SetSecurityDescriptorDacl | STUB | TRUE sin hacer nada | sí (1/1) | arranque: ¿es administrador? | x86_shims_win32_ui.cpp:619 | C |
| SetSecurityDescriptorGroup | STUB | TRUE sin hacer nada | sí (1/1) | arranque: ¿es administrador? | x86_shims_win32_ui.cpp:711 | C |
| SetSecurityDescriptorOwner | STUB | TRUE sin hacer nada | sí (1/1) | arranque: ¿es administrador? | x86_shims_win32_ui.cpp:711 | C |

### AVIFIL32.dll (8)

| Función | Clase | Qué falta | ¿Corre? | Subsistema | Shim | Prio |
|---|---|---|---|---|---|---|
| AVIFileCreateStreamA | STUB | E_FAIL: la grabación de video no existe | no (0/1) | captura de video del juego | x86_shims_win32_ui.cpp:1423 | B |
| AVIFileExit | STUB | S_OK sin hacer nada | no (0/1) | captura de video | x86_shims_win32_ui.cpp:1412 | B |
| AVIFileInit | STUB | S_OK sin hacer nada | no (0/1) | captura de video | x86_shims_win32_ui.cpp:1411 | B |
| AVIFileOpenA | STUB | E_FAIL: el juego no puede grabar; falta un escritor AVI (RIFF) real | no (0/1) | captura de video | x86_shims_win32_ui.cpp:1419 | B |
| AVIFileRelease | STUB | Nada que liberar | no (0/1) | captura de video | x86_shims_win32_ui.cpp:1413 | B |
| AVIStreamRelease | STUB | Nada que liberar | no (0/1) | captura de video | x86_shims_win32_ui.cpp:1416 | B |
| AVIStreamSetFormat | STUB | Finge S_OK | no (0/1) | captura de video | x86_shims_win32_ui.cpp:1427 | B |
| AVIStreamWrite | STUB | Finge S_OK y descarta los cuadros | no (0/1) | captura de video | x86_shims_win32_ui.cpp:1431 | B |

### d3d9.dll (1)

| Función | Clase | Qué falta | ¿Corre? | Subsistema | Shim | Prio |
|---|---|---|---|---|---|---|
| Direct3DCreate9 | FIEL | — | sí (1/1) | video (otra sesión) | x86_shims_dx.cpp:1563 | — |

### DSOUND.dll (1)

| Función | Clase | Qué falta | ¿Corre? | Subsistema | Shim | Prio |
|---|---|---|---|---|---|---|
| DirectSoundCreate | FIEL | Ver tabla COM | sí (1/1) | sonido | x86_shims_dx.cpp:1532 | — |

### GDI32.dll (16)

| Función | Clase | Qué falta | ¿Corre? | Subsistema | Shim | Prio |
|---|---|---|---|---|---|---|
| CreateCompatibleBitmap | STUB | Handle fijo 0x6C60 | no (0/1) | GDI: captura de pantalla (0x6d8a30) | x86_shims_win32_ui.cpp:1841 | B |
| CreateCompatibleDC | STUB | Handle fijo 0x6C30 | no (0/1) | GDI: captura de pantalla | x86_shims_win32_ui.cpp:1625 | B |
| CreateDCA | PARCIAL | Devuelve el HDC único; basta para GetDeviceCaps | sí (1/1) | consulta del escritorio (0x688221) | x86_shims_win32_ui.cpp:1862 | C |
| CreateDIBSection | STUB | 1 MB fijo sin leer BITMAPINFO: con 1552×1008×32 bpp (6 MB) el juego escribe fuera del bloque | no (0/1) | GDI: captura de pantalla (0x6d8bde) | x86_shims_win32_ui.cpp:1913 | B |
| CreateSolidBrush | STUB | Handle fijo; el fondo lo tapa Direct3D | sí (1/1) | fondo de ventana | x86_shims_win32_ui.cpp:1622 | C |
| DeleteDC | STUB | TRUE; no hay DC reales | sí (1/3) | GDI | x86_shims_win32_ui.cpp:1526 | C |
| DeleteObject | FIEL | Solo borra los mapas de bits de cursor (los únicos reales) | sí (2/10) | GDI / cursor | x86_shims_win32_ui.cpp:1537 | — |
| GetClipBox | PARCIAL | Siempre el escritorio completo | no (0/1) | GDI | x86_shims_win32_ui.cpp:1766 | C |
| GetDCOrgEx | STUB | TRUE sin escribir el POINT; no corre | no (0/1) | GDI | x86_shims_win32_ui.cpp:1631 | C |
| GetDIBits | PARCIAL | Real para cursores; sobre otro mapa de bits finge haber copiado las líneas y no escribe nada | no (0/4) | GDI / cursor / captura | x86_shims_win32_ui.cpp:1932 | B |
| GetDeviceCaps | PARCIAL | Cubre HORZRES/VERTRES/BITSPIXEL/PLANES/LOGPIXELS; los demás índices dan 0 (faltan VREFRESH, SIZEPALETTE...) | sí (1/3) | detección de pantalla | x86_shims_win32_ui.cpp:1776 | C |
| GetObjectA | PARCIAL | Real para cursores; para otro objeto devuelve todo en ceros con éxito | no (0/2) | GDI / cursor | x86_shims_win32_ui.cpp:1818 | B |
| GetStockObject | STUB | Handle fijo | no (0/1) | GDI | x86_shims_win32_ui.cpp:1628 | C |
| SelectObject | STUB | Handle fijo 0x6C50 en vez del objeto anterior; no hay DC reales | no (0/2) | GDI | x86_shims_win32_ui.cpp:1762 | C |
| SetDIBits | STUB | Finge haber copiado las líneas | no (0/1) | GDI: captura de pantalla | x86_shims_win32_ui.cpp:1981 | B |
| StretchBlt | STUB | TRUE sin copiar píxeles | no (0/2) | GDI: captura de pantalla | x86_shims_win32_ui.cpp:1990 | B |

### IMM32.dll (8)

| Función | Clase | Qué falta | ¿Corre? | Subsistema | Shim | Prio |
|---|---|---|---|---|---|---|
| ImmGetCandidateListW | STUB | 0 siempre: sin candidatos | no (0/1) | IME (ja/ko/zh) | x86_shims_win32_ui.cpp:1236 | B |
| ImmGetCompositionStringW | STUB | 0 siempre: sin composición | no (0/1) | IME (ja/ko/zh) | x86_shims_win32_ui.cpp:1228 | B |
| ImmGetContext | STUB | HIMC fijo 0x6A00 aunque no haya IME; lo honesto es NULL o un contexto real | sí (1/1) | IME / campo de texto | x86_shims_win32_ui.cpp:1210 | B |
| ImmGetOpenStatus | FIEL | FALSE fijo: correcto con IME cerrado | sí (1/1) | IME / campo de texto | x86_shims_win32_ui.cpp:1217 | — |
| ImmNotifyIME | STUB | TRUE sin hacer nada | no (0/1) | IME | x86_shims_win32_ui.cpp:1224 | B |
| ImmReleaseContext | FIEL | — | sí (1/1) | IME | x86_shims_win32_ui.cpp:1213 | — |
| ImmSetCompositionStringW | STUB | TRUE sin hacer nada | no (0/1) | IME | x86_shims_win32_ui.cpp:1232 | B |
| ImmSetOpenStatus | STUB | TRUE sin hacer nada | no (0/1) | IME | x86_shims_win32_ui.cpp:1220 | B |

### KERNEL32.dll (177)

| Función | Clase | Qué falta | ¿Corre? | Subsistema | Shim | Prio |
|---|---|---|---|---|---|---|
| CloseHandle | PARCIAL | Con eventos, mutex y semáforos devuelve TRUE sin destruirlos: fuga, un objeto con nombre sigue "existiendo" y tras 262.144 handles IsSyncHandle deja de reconocerlos (CloseHandle falla). Los hilos igual | sí (14/30) | núcleo | x86_shims_kernel.cpp:1380 | B |
| CompareStringA | PARCIAL | Comparación ordinal; solo NORM_IGNORECASE y solo ASCII. Windows ordena por idioma (á junto a a, ignora guiones); sin cch=0/flags inválidos ni SetLastError | no (0/2) | texto: orden alfabético de listas (0x10c6112, strcoll) | x86_shims_kernel.cpp:2751 | A |
| CompareStringW | PARCIAL | Igual que CompareStringA | no (0/2) | texto: orden alfabético (CRT strcoll/wcscoll) | x86_shims_kernel.cpp:2757 | A |
| CopyFileA | FIEL | Sin referencia estática en el exe (usa CopyFileW) | sin referencia estática | archivos | x86_shims_kernel.cpp:1686 | — |
| CreateDirectoryA | FIEL | — | sí (1/1) | archivos / guardar | x86_shims_kernel.cpp:1456 | — |
| CreateEventA | FIEL | — | sí (2/2) | hilos | x86_shims_sync.cpp:205 | — |
| CreateFileA | PARCIAL | Ignora share mode (nunca hay ERROR_SHARING_VIOLATION) y banderas (DELETE_ON_CLOSE); abrir una carpeta "funciona" en vez de ERROR_ACCESS_DENIED; crea carpetas padre que Windows exige; CREATE_ALWAYS no da ERROR_ALREADY_EXISTS. Vive en win32_vfs.cpp | sí (2/7) | archivos / guardar / streams | x86_shims_kernel.cpp:206 | B |
| CreateFileMappingA | PARCIAL | Real desde shims-lote-s2; faltan el nombre (no comparte con otro proceso ni da ERROR_ALREADY_EXISTS) y OpenFileMapping | sí (1/3) | cRZTimer, streams STLport, D3DX | x86_shims_kernel.cpp:683 | B |
| CreateFileW | PARCIAL | Como CreateFileA | no (0/2) | archivos (D3DX) | x86_shims_kernel.cpp:220 | B |
| CreateMutexA | FIEL | — | sí (3/4) | hilos | x86_shims_sync.cpp:231 | — |
| CreateProcessA | STUB | Falla con ERROR_FILE_NOT_FOUND, honesto; no hay procesos hijos en el invitado | no (0/1) | CRT _spawn/system (0xe71a79) | x86_shims_kernel.cpp:1878 | C |
| CreateThread | FIEL | — | sí (2/2) | hilos | x86_shims_kernel.cpp:1995 | — |
| DeleteCriticalSection | FIEL | — | sí (4/6) | hilos | x86_shims_kernel.cpp:881 | — |
| DeleteFileA | FIEL | — | no (0/3) | archivos | x86_shims_kernel.cpp:1659 | — |
| EnterCriticalSection | FIEL | — | sí (6/10) | hilos | x86_shims_kernel.cpp:863 | — |
| EnumResourceNamesA | STUB | FALSE; el ícono lo pone macOS | sí (1/1) | ícono de la ventana (0x697b9b) | x86_shims_kernel.cpp:2892 | C |
| EnumSystemLocalesA | STUB | TRUE sin llamar al callback: el CRT no encuentra el idioma y setlocale(LC_COLLATE, idioma) falla. Se quedan en "C" LC_COLLATE, LC_MONETARY, LC_NUMERIC y LC_TIME, y no llega a _setmbcp(-4). Corre en cada arranque (cadena 0x10c61f9 → 0x4108f0 → 0xe5e63e) | sí (1/3) | idioma: setlocale del juego (0x10c61d4 → CRT 0xe68506) | x86_shims_kernel_misc.cpp:423 | A |
| ExitProcess | PARCIAL | Solo termina el hilo que llama; desde un hilo que no es el principal el programa sigue. No pasa el código de salida | sí (1/3) | salida | x86_shims_kernel.cpp:383 | B |
| ExitThread | FIEL | — | sí (1/1) | hilos | x86_shims_kernel.cpp:2052 | — |
| FileTimeToLocalFileTime | PARCIAL | Copia sin aplicar la zona horaria | sí (3/6) | fecha de archivos: CRT _stat (0x10afe50) → fechas de paquetes, miniaturas, instantáneas y carpetas de Descargas | x86_shims_kernel.cpp:2993 | A |
| FileTimeToSystemTime | STUB | Siempre 2026-01-01 12:00, ignora la entrada: todos los .package tienen la misma fecha y la comparación de 0x73ff80 (fecha guardada contra fecha del paquete) nunca detecta un archivo cambiado | sí (3/4) | fecha de archivos: CRT _stat (0x10afe6c/0x10afef3/0x10aff7c) | x86_shims_kernel.cpp:3013 | A |
| FindClose | FIEL | — | sí (1/2) | archivos | x86_shims_kernel.cpp:2495 | — |
| FindCloseChangeNotification | FIEL | — | sí (1/1) | vigilante de carpetas | x86_shims_kernel.cpp:3402 | — |
| FindFirstChangeNotificationA | PARCIAL | Handle válido que nunca se señala: soltar un .package con el juego abierto no se detecta. En Mac se hace con FSEvents | sí (1/1) | vigilante de carpetas (0x7c0086, Descargas) | x86_shims_kernel.cpp:3369 | B |
| FindFirstFileA | PARCIAL | Nombres 8.3 vacíos y las tres fechas iguales (mtime); sin atributo de solo lectura ni oculto; sin dwReserved. Datos y fecha reales | sí (1/1) | archivos | x86_shims_kernel.cpp:2449 | B |
| FindNextChangeNotification | PARCIAL | Como FindFirstChangeNotificationA | sí (1/1) | vigilante de carpetas | x86_shims_kernel.cpp:3394 | B |
| FindNextFileA | PARCIAL | Como FindFirstFileA | no (0/1) | archivos | x86_shims_kernel.cpp:2477 | B |
| FindResourceA | PARCIAL | Solo el primer idioma | no (0/1) | recursos del exe | x86_shims_kernel_misc.cpp:151 | C |
| FlushConsoleInputBuffer | STUB | No hay consola | no (0/1) | consola | x86_shims_kernel_misc.cpp:299 | C |
| FlushFileBuffers | STUB | TRUE sin vaciar: los datos siguen en el búfer stdio del VFS. Si el juego muere antes de cerrar, se pierden, y otro handle al mismo archivo lee datos viejos. Falta fflush + fsync (F_FULLFSYNC opcional) | sí (1/2) | guardar (0x41e6eb) | x86_shims_kernel.cpp:1644 | A |
| FormatMessageA | PARCIAL | Texto "Win32 status 0x…" en vez del mensaje; ignora FROM_STRING, argumentos e idioma | no (0/2) | mensajes de error | x86_shims_kernel.cpp:1897 | B |
| FreeEnvironmentStringsA | FIEL | — | no (0/1) | CRT | x86_shims_kernel_misc.cpp:142 | — |
| FreeEnvironmentStringsW | FIEL | — | sí (1/1) | CRT | x86_shims_kernel.cpp:1247 | — |
| FreeLibrary | PARCIAL | No descarga (a propósito: los punteros entregados siguen vivos) | sí (5/19) | módulos | x86_guest_modules.cpp:706 | C |
| GetACP | STUB | 1252 fijo: polaco, checo, húngaro, ruso, tailandés, ja, ko y zh quedan mal (abierto en AGENTS.md "Idiomas") | sí (2/2) | texto / idiomas | x86_shims_kernel.cpp:957 | B |
| GetCPInfo | PARCIAL | Siempre MaxCharSize 1: falta LeadByte de 932/936/949/950, DefaultChar y el fallo con páginas inválidas | sí (2/5) | texto / CRT mbcs | x86_shims_kernel.cpp:962 | B |
| GetCommandLineA | PARCIAL | "Sims2EP9.exe" fijo, sin argumentos: no se pueden pasar banderas del juego; no es el del invitado real | sí (1/1) | arranque: argumentos | x86_shims_kernel.cpp:917 | B |
| GetCommandLineW | PARCIAL | Igual que GetCommandLineA, y sin comillas | sí (2/2) | arranque: argumentos | x86_shims_kernel.cpp:928 | B |
| GetComputerNameA | PARCIAL | "MACKY-MAC" fijo; sin ERROR_BUFFER_OVERFLOW | sí (1/1) | identidad | x86_shims_kernel.cpp:3035 | C |
| GetConsoleMode | STUB | FALSE: no hay consola | no (0/1) | consola | x86_shims_kernel_misc.cpp:269 | C |
| GetCurrentDirectoryA | PARCIAL | Ruta fija "C:\Program Files\The Sims 2\EP9\TSBin"; no sigue a SetCurrentDirectory | sí (1/3) | archivos / CRT _getcwd (0xe5f9e8) | x86_shims_kernel.cpp:2501 | B |
| GetCurrentProcess | FIEL | — | sí (4/14) | núcleo | x86_shims_kernel.cpp:1138 | — |
| GetCurrentProcessId | FIEL | — | sí (4/7) | núcleo | x86_shims_kernel.cpp:440 | — |
| GetCurrentThread | FIEL | — | sí (2/9) | hilos | x86_shims_kernel.cpp:450 | — |
| GetCurrentThreadId | FIEL | — | sí (6/10) | hilos | x86_shims_kernel.cpp:445 | — |
| GetDateFormatA | STUB | Siempre "2026-11-27". Hoy no corre porque setlocale falla; al arreglar EnumSystemLocalesA queda activo: van juntos | no (0/1) | CRT strftime con LC_TIME del idioma (0xe66c09) | x86_shims_kernel.cpp:2783 | A |
| GetDiskFreeSpaceA | STUB | Constante ~60 GB; debe usar statvfs | no (0/1) | espacio en disco | x86_shims_kernel_misc.cpp:223 | B |
| GetDiskFreeSpaceExA | STUB | 50 GB fijos; la pregunta 0x40014 de disco lleno nunca sale. Ignora la ruta | sí (1/1) | arranque: poco espacio (0xee455f) | x86_shims_kernel.cpp:2580 | B |
| GetDriveTypeA | STUB | Siempre DRIVE_FIXED: una ruta inválida debería dar DRIVE_NO_ROOT_DIR | sí (1/4) | CRT _stat/_getdcwd, instalador de discos | x86_shims_kernel.cpp:2592 | B |
| GetEnvironmentStrings | PARCIAL | Bloque fijo "PATH=C:\"; no refleja SetEnvironmentVariable | no (0/1) | CRT | x86_shims_kernel_misc.cpp:133 | C |
| GetEnvironmentStringsW | PARCIAL | Igual | sí (1/1) | CRT | x86_shims_kernel.cpp:1236 | C |
| GetEnvironmentVariableA | PARCIAL | Solo ve lo que el invitado puso: faltan TEMP, USERPROFILE, WINDIR, etc. | no (0/1) | configuración | x86_shims_kernel_misc.cpp:115 | B |
| GetExitCodeProcess | STUB | STILL_ACTIVE fijo; no hay hijos | no (0/1) | procesos | x86_shims_kernel.cpp:1821 | C |
| GetExitCodeThread | FIEL | — | sí (1/1) | hilos | x86_shims_sync.cpp:389 | — |
| GetFileAttributesA | PARCIAL | Solo DIRECTORY o NORMAL (la búsqueda da ARCHIVE): no informa solo lectura ni oculto; ERROR_PATH_NOT_FOUND nunca | no (0/2) | archivos | x86_shims_kernel.cpp:1589 | B |
| GetFileInformationByHandle | PARCIAL | Sin fechas, serie de volumen ni índice; un handle inválido da TRUE | no (0/1) | CRT _fstat | x86_shims_kernel.cpp:2307 | B |
| GetFileSize | FIEL | — | sí (1/5) | archivos | x86_shims_kernel.cpp:1539 | — |
| GetFileType | STUB | Siempre FILE_TYPE_CHAR: STLport trata todo archivo como no regular, así que no mapea, in_avail/tamaño dan 0 y el CRT marca FDEV (_isatty verdadero). Debe dar FILE_TYPE_DISK para archivos, CHAR para estándar y UNKNOWN + error si es inválido | sí (3/5) | streams STLport (0xe56565 = __is_regular_file) y CRT _open (0xe6ecb9) | x86_shims_kernel.cpp:1058 | A |
| GetFullPathNameA | STUB | Devuelve la entrada tal cual y lpFilePart = NULL: no resuelve rutas relativas, "..", ni "X:." | sí (1/6) | CRT _fullpath/_getdcwd (0xe5f8b4, "X:.") | x86_shims_kernel.cpp:2524 | B |
| GetLastError | FIEL | Se guarda por hilo invitado (x86_hybrid.cpp:1971); no escribe TEB+0x34 | sí (5/53) | núcleo | x86_shims_kernel.cpp:378 | — |
| GetLocalTime | FIEL | — | no (0/3) | reloj | x86_shims_kernel.cpp:601 | — |
| GetLocaleInfoA | PARCIAL | Ignora el LCID: todo en-US, y los LCTYPE no modelados devuelven "en-US". El CRT necesita nombre de idioma/país, separador decimal y página de códigos de cada LCID | sí (2/8) | idioma: CRT setlocale y teclado (0x1004) | x86_shims_kernel.cpp:2687 | A |
| GetLocaleInfoW | PARCIAL | Igual que GetLocaleInfoA | no (0/5) | idioma: CRT localeconv | x86_shims_kernel.cpp:2700 | A |
| GetLogicalDriveStringsA | FIEL | — | no (0/2) | discos | x86_shims_kernel_misc.cpp:214 | — |
| GetModuleFileNameA | FIEL | — | sí (1/5) | módulos | x86_guest_modules.cpp:765 | — |
| GetModuleHandleA | FIEL | — | sí (20/25) | módulos | x86_guest_modules.cpp:630 | — |
| GetOEMCP | STUB | 437 fijo | no (0/1) | CRT | x86_shims_kernel.cpp:958 | C |
| GetPriorityClass | STUB | NORMAL fijo: no recuerda SetPriorityClass | sí (1/3) | rendimiento | x86_shims_kernel.cpp:471 | C |
| GetProcAddress | FIEL | — | sí (19/28) | módulos | x86_guest_modules.cpp:714 | — |
| GetProcessHeap | FIEL | — | sí (2/7) | memoria | x86_shims_kernel.cpp:1333 | — |
| GetProcessTimes | STUB | Ceros: el perfil de CPU del juego queda en 0. Falta el tiempo de CPU real | sí (1/1) | medidor de CPU (0xfd1330) | x86_shims_kernel.cpp:1828 | B |
| GetStartupInfoA | FIEL | — | sí (2/2) | arranque | x86_shims_kernel.cpp:939 | — |
| GetStdHandle | PARCIAL | Handles ficticios 0x10-0x1F; una app sin consola recibe 0 | sí (1/3) | CRT | x86_shims_kernel.cpp:1055 | C |
| GetStringTypeA | STUB | Todo C1_DEFINED: nada es letra, mayúscula, espacio ni dígito | no (0/2) | CRT ctype/mbctype | x86_shims_kernel_misc.cpp:393 | B |
| GetStringTypeW | STUB | Todo C1_DEFINED (0x100). Las tablas _mbctype/_mbcasemap quedan vacías; hoy nadie las lee salvo parse_cmdline, pero con setlocale(LC_CTYPE) isalpha/toupper quedarían en cero. cch -1 no soportado | sí (2/4) | CRT: tablas de mbctype (0xe68839, en cada arranque) | x86_shims_kernel.cpp:972 | B |
| GetSystemInfo | PARCIAL | Sin dwActiveProcessorMask, dwProcessorType ni dwAllocationGranularity (0; debe ser 65536) | sí (2/6) | CPU, D3DX, medidor (2 sitios corren) | x86_shims_kernel.cpp:832 | B |
| GetSystemTimeAsFileTime | FIEL | — | sí (4/4) | reloj | x86_shims_kernel.cpp:577 | — |
| GetTempPathA | PARCIAL | C:\Temp\ fijo; devuelve 8 aunque el búfer no alcance (Windows da el tamaño con NUL) | no (0/1) | temporales | x86_shims_kernel.cpp:1411 | B |
| GetThreadPriority | STUB | 0 fijo: no recuerda SetThreadPriority | sí (1/3) | hilos / medición de CPU | x86_shims_kernel.cpp:463 | B |
| GetTickCount | FIEL | — | sí (1/2) | reloj | x86_shims_kernel.cpp:532 | — |
| GetTimeFormatA | STUB | Siempre "13:00:00". Va con EnumSystemLocalesA | no (0/1) | CRT strftime con LC_TIME del idioma | x86_shims_kernel.cpp:2804 | A |
| GetTimeZoneInformation | PARCIAL | Solo Bias: sin nombres ni fechas de horario de verano (correcto en la práctica para la hora actual; mal para fechas viejas en zonas con verano) | sí (1/1) | CRT localtime | x86_shims_kernel.cpp:589 | B |
| GetUserDefaultLCID | FIEL | — | no (0/2) | idioma | x86_shims_kernel.cpp:2235 | — |
| GetVersion | FIEL | — | sí (5/7) | arranque | x86_shims_kernel.cpp:1061 | — |
| GetVersionExA | FIEL | — | sí (5/8) | arranque | x86_shims_kernel.cpp:1062 | — |
| GetVolumeInformationA | FIEL | Hecha en shims-lote-s2 | sí (2/2) | fechas de archivos: ¿NTFS? (0x750ba0, 0x7ad2d0) | x86_shims_kernel.cpp:2605 | — |
| GetWindowsDirectoryA | FIEL | — | sí (1/4) | rutas | x86_shims_kernel.cpp:2217 | — |
| GlobalAlloc | FIEL | — | no (0/3) | portapapeles | x86_shims_kernel.cpp:1953 | — |
| GlobalFree | FIEL | — | no (0/6) | portapapeles | x86_shims_kernel.cpp:1965 | — |
| GlobalLock | PARCIAL | Memoria fija: handle = puntero (válido) | no (0/3) | portapapeles | x86_shims_kernel.cpp:1970 | C |
| GlobalMemoryStatus | PARCIAL | dwMemoryLoad fijo 25; AvailPhys y AvailVirtual son constantes, no miden el uso | sí (1/4) | ajuste de memoria (0xeb8825) | x86_shims_kernel.cpp:1401 | B |
| GlobalSize | FIEL | — | no (0/2) | portapapeles | x86_shims_kernel.cpp:1976 | — |
| GlobalUnlock | PARCIAL | TRUE fijo; no lleva cuenta de bloqueos | no (0/6) | portapapeles | x86_shims_kernel.cpp:1973 | C |
| HeapAlloc | FIEL | — | sí (3/8) | memoria | x86_shims_kernel.cpp:1338 | — |
| HeapCreate | PARCIAL | Todos los heaps son el mismo; HeapDestroy no libera | sí (1/1) | memoria | x86_shims_kernel.cpp:1098 | C |
| HeapDestroy | STUB | No libera | no (0/1) | memoria | x86_shims_kernel.cpp:1102 | C |
| HeapFree | FIEL | — | sí (2/7) | memoria | x86_shims_kernel.cpp:1347 | — |
| HeapReAlloc | FIEL | — | sí (1/3) | memoria | x86_shims_kernel.cpp:1036 | — |
| HeapSize | FIEL | — | sí (1/1) | memoria | x86_shims_kernel.cpp:1030 | — |
| InitializeCriticalSection | PARCIAL | No escribe la estructura ni borra el estado anterior de esa dirección: si la memoria se reutiliza sin DeleteCriticalSection queda un dueño viejo (bloqueo eterno posible) | sí (4/5) | hilos | x86_shims_kernel.cpp:645 | B |
| InterlockedCompareExchange | FIEL | — | sí (2/2) | hilos | x86_shims_kernel.cpp:2969 | — |
| InterlockedDecrement | FIEL | — | sí (13/22) | hilos | x86_shims_kernel.cpp:2938 | — |
| InterlockedExchange | FIEL | — | sí (2/5) | hilos | x86_shims_kernel.cpp:2949 | — |
| InterlockedIncrement | FIEL | — | sí (10/19) | hilos | x86_shims_kernel.cpp:2927 | — |
| IsBadCodePtr | FIEL | — | no (0/1) | diagnóstico | x86_shims_kernel_misc.cpp:190 | — |
| IsBadReadPtr | PARCIAL | Solo prueba los primeros 64 bytes | no (0/2) | diagnóstico | x86_shims_kernel.cpp:388 | B |
| IsBadWritePtr | STUB | Solo mira NULL; todo lo demás "se puede escribir" | no (0/1) | diagnóstico | x86_shims_kernel.cpp:397 | B |
| IsProcessorFeaturePresent | PARCIAL | Solo 6, 10 y 23; faltan MMX (3), RDTSC (8) y SSE3 (13). 3DNow! (7) bien en 0 | sí (1/1) | D3DX: camino SSE | x86_shims_kernel.cpp:1109 | C |
| IsValidCodePage | STUB | TRUE para todo | no (0/1) | CRT | x86_shims_kernel.cpp:959 | B |
| IsValidLocale | STUB | TRUE para todo | no (0/1) | CRT setlocale | x86_shims_kernel.cpp:2770 | B |
| LCMapStringA | PARCIAL | tolower/toupper del host en C: solo ASCII, sin acentos 1252, sin LCMAP_SORTKEY | no (0/5) | CRT ANSI | x86_shims_kernel_misc.cpp:405 | B |
| LCMapStringW | STUB | Copia sin cambiar mayúsculas y minúsculas; ignora las banderas, y con cch -1 devuelve 1. Va con GetStringTypeW | sí (3/6) | CRT: tablas de mayúsculas (0xe6615c, 0xe6620b) | x86_shims_kernel.cpp:983 | B |
| LeaveCriticalSection | FIEL | — | sí (5/8) | hilos | x86_shims_kernel.cpp:872 | — |
| LoadLibraryA | FIEL | — | sí (8/23) | módulos | x86_guest_modules.cpp:678 | — |
| LoadLibraryW | FIEL | — | no (0/1) | módulos | x86_guest_modules.cpp:684 | — |
| LoadResource | FIEL | — | no (0/1) | recursos del exe | x86_shims_kernel_misc.cpp:166 | — |
| LocalAlloc | FIEL | — | sí (1/1) | memoria | x86_shims_win32_ui.cpp:583 | — |
| LocalFileTimeToFileTime | PARCIAL | Copia sin zona horaria | no (0/2) | CRT _utime (0x10b00da) | x86_shims_kernel.cpp:2993 | B |
| LocalFree | FIEL | — | sí (2/3) | memoria | x86_shims_win32_ui.cpp:589 | — |
| LockResource | FIEL | — | no (0/1) | recursos del exe | x86_shims_kernel_misc.cpp:174 | — |
| MapViewOfFile | FIEL | Hecha en shims-lote-s2; FILE_MAP_WRITE vuelve al archivo solo al vaciar o desmapear | sí (1/3) | cRZTimer, streams, D3DX | x86_shims_kernel.cpp:685 | — |
| MoveFileA | FIEL | — | no (0/1) | archivos | x86_shims_kernel.cpp:1670 | — |
| MultiByteToWideChar | PARCIAL | Solo 1252/ACP; UTF-8 (65001) y las páginas 125x/93x/949/950 copian el byte crudo; con búfer corto devuelve el total en vez de 0 + ERROR_INSUFFICIENT_BUFFER; ignora MB_ERR_INVALID_CHARS. El juego convierte UTF-8 por su cuenta | sí (5/16) | texto: conversor del juego (0x4120e6) y CRT | x86_shims_kernel.cpp:1280 | B |
| OpenEventA | FIEL | — | no (0/1) | instancia única (0xee28a2) | x86_shims_sync.cpp:247 | — |
| OutputDebugStringA | FIEL | — | no (0/7) | diagnóstico | x86_shims_kernel.cpp:548 | — |
| PeekNamedPipe | STUB | FALSE sin error | no (0/1) | CRT _fstat | x86_shims_kernel_misc.cpp:312 | C |
| PulseEvent | PARCIAL | Deja el evento señalado hasta el próximo wait: despertar espurio si nadie esperaba, y un evento manual se queda señalado para siempre | sí (1/2) | eventos GZ (0xec74e6: Signal de auto-reset; corre) | x86_shims_sync.cpp:278 | B |
| QueryPerformanceCounter | FIEL | — | sí (15/21) | reloj | x86_shims_kernel.cpp:626 | — |
| QueryPerformanceFrequency | FIEL | — | sí (3/6) | reloj | x86_shims_kernel.cpp:636 | — |
| QueueUserAPC | FIEL | — | sí (1/1) | hilos GZ | x86_shims_kernel.cpp:2919 | — |
| RaiseException | FIEL | — | sí (1/3) | excepciones C++ | x86_shims_kernel.cpp:3269 | — |
| ReadConsoleInputA | STUB | No hay consola | no (0/1) | consola | x86_shims_kernel_misc.cpp:305 | C |
| ReadFile | FIEL | lpOverlapped se ignora (el juego no lo usa) | sí (3/7) | archivos / guardar | x86_shims_kernel.cpp:1356 | — |
| ReleaseMutex | FIEL | — | sí (3/4) | hilos | x86_shims_sync.cpp:306 | — |
| RemoveDirectoryA | FIEL | — | no (0/3) | archivos | x86_shims_kernel.cpp:3346 | — |
| ResetEvent | PARCIAL | Handle inválido da TRUE | sí (1/1) | hilos | x86_shims_sync.cpp:268 | B |
| ResumeThread | FIEL | — | sí (1/1) | hilos | x86_shims_kernel.cpp:2006 | — |
| RtlUnwind | FIEL | — | no (0/1) | excepciones C++ | x86_shims_kernel.cpp:3305 | — |
| SetConsoleCtrlHandler | STUB | No hay consola | no (0/1) | consola | x86_shims_kernel_misc.cpp:263 | C |
| SetConsoleMode | STUB | No hay consola | no (0/1) | consola | x86_shims_kernel_misc.cpp:269 | C |
| SetEndOfFile | FIEL | Hecha en shims-lote-s2 | sí (2/3) | guardar | x86_shims_kernel.cpp:1637 | — |
| SetEnvironmentVariableA | PARCIAL | Guarda, pero GetEnvironmentStrings no lo refleja | no (0/2) | CRT _putenv | x86_shims_kernel_misc.cpp:125 | C |
| SetEvent | PARCIAL | Handle inválido da TRUE en vez de ERROR_INVALID_HANDLE | sí (2/3) | hilos | x86_shims_sync.cpp:259 | B |
| SetFileAttributesA | STUB | TRUE si existe, pero no aplica nada (READONLY); sin referencia estática | sin referencia estática | archivos | x86_shims_kernel.cpp:1628 | B |
| SetFilePointer | FIEL | Hecha en shims-lote-s2 | sí (4/20) | archivos / guardar | x86_shims_kernel.cpp:1510 | — |
| SetFileTime | STUB | TRUE sin cambiar la fecha | no (0/1) | CRT _utime (0x10b0162) | x86_shims_kernel_misc.cpp:239 | B |
| SetHandleCount | FIEL | — | sí (1/1) | CRT | x86_shims_kernel.cpp:1052 | — |
| SetLastError | FIEL | — | sí (4/22) | núcleo | x86_shims_kernel.cpp:1045 | — |
| SetPriorityClass | STUB | TRUE sin efecto; el planificador del host manda | sí (1/5) | rendimiento | x86_shims_kernel.cpp:479 | C |
| SetStdHandle | STUB | TRUE sin efecto | no (0/2) | CRT | x86_shims_kernel_misc.cpp:269 | C |
| SetThreadExecutionState | STUB | No crea una aserción de energía de macOS (SDL ya frena el protector); devuelve 0x80000000 fijo | sí (1/2) | evitar que la pantalla se duerma (0x694853) | x86_shims_kernel.cpp:2902 | B |
| SetThreadPriority | STUB | TRUE sin efecto ni registro | sí (3/6) | hilos (audio, carga) | x86_shims_kernel.cpp:455 | B |
| SetUnhandledExceptionFilter | STUB | Devuelve 0 y no guarda el filtro; un crash del invitado termina la corrida igual | sí (4/7) | reporte de errores | x86_shims_kernel.cpp:1105 | C |
| SizeofResource | FIEL | — | no (0/1) | recursos del exe | x86_shims_kernel_misc.cpp:180 | — |
| Sleep | FIEL | — | sí (4/12) | reloj / hilos | x86_shims_kernel.cpp:537 | — |
| SleepEx | FIEL | — | sí (2/3) | hilos GZ | x86_shims_sync.cpp:326 | — |
| SuspendThread | FIEL | — | sí (1/2) | hilos | x86_shims_kernel.cpp:2010 | — |
| SystemTimeToFileTime | STUB | Constante; ignora la entrada. Arreglar con FileTimeToSystemTime | no (0/1) | CRT _utime (0x10b00b6) | x86_shims_kernel.cpp:3024 | B |
| TerminateProcess | PARCIAL | Como ExitProcess; ignora el handle | no (0/4) | salida | x86_shims_kernel.cpp:1048 | C |
| TlsAlloc | PARCIAL | 64 índices sin reutilizar | no (0/1) | CRT (solo sin Fls) | x86_shims_kernel.cpp:888 | C |
| TlsFree | STUB | No libera el índice | no (0/1) | CRT | x86_shims_kernel.cpp:892 | C |
| TlsGetValue | FIEL | — | no (0/1) | CRT | x86_shims_kernel.cpp:896 | — |
| TlsSetValue | FIEL | — | no (0/1) | CRT | x86_shims_kernel.cpp:904 | — |
| UnhandledExceptionFilter | PARCIAL | No llama al filtro registrado; registra y pide terminar | no (0/2) | reporte de errores | x86_shims_kernel.cpp:2128 | C |
| UnmapViewOfFile | FIEL | Hecha en shims-lote-s2 | sí (1/8) | mapeos | x86_shims_kernel.cpp:737 | — |
| VirtualAlloc | FIEL | Ignora las protecciones | sí (4/12) | memoria | x86_shims_kernel.cpp:328 | — |
| VirtualFree | FIEL | — | sí (3/10) | memoria | x86_shims_kernel.cpp:405 | — |
| VirtualProtect | STUB | TRUE sin cambiar; la protección anterior es siempre PAGE_EXECUTE_READ | no (0/3) | parches de código (0x6cce32), pila CRT | x86_shims_kernel.cpp:319 | B |
| VirtualQuery | PARCIAL | Una página por respuesta; AllocationBase = la página. El CRT usa AllocationBase para la pila (0xe667f6) | no (0/4) | CRT pila/SEH, validación de punteros | x86_shims_kernel_misc.cpp:198 | B |
| WaitForMultipleObjects | PARCIAL | Sin WAIT_ABANDONED; un handle desconocido cuenta como señalado | sí (2/2) | hilos | x86_shims_sync.cpp:353 | B |
| WaitForSingleObject | PARCIAL | Sin WAIT_ABANDONED (hilo que muere con un mutex lo deja tomado para siempre); handle desconocido = señalado | sí (5/8) | hilos | x86_shims_sync.cpp:341 | B |
| WideCharToMultiByte | PARCIAL | Solo 1252/ACP; otras páginas truncan al byte bajo; con búfer corto devuelve el total en vez de 0 + ERROR_INSUFFICIENT_BUFFER; sin WC_NO_BEST_FIT_CHARS | sí (4/17) | texto: conversor del juego (0x412111) y CRT | x86_shims_kernel.cpp:1251 | B |
| WriteFile | FIEL | lpOverlapped se ignora | sí (3/8) | archivos / guardar | x86_shims_kernel.cpp:1566 | — |
| lstrcmpiA | PARCIAL | Solo pliega ASCII (Windows usa el idioma) | sí (1/2) | texto | x86_shims_kernel.cpp:1183 | B |
| lstrcpyA | FIEL | — | no (0/1) | texto | x86_shims_kernel.cpp:1203 | — |
| lstrcpynA | FIEL | — | no (0/1) | texto | x86_shims_kernel.cpp:1224 | — |
| lstrlenA | FIEL | — | no (0/1) | texto | x86_shims_kernel.cpp:1195 | — |

### MSVFW32.dll (8)

| Función | Clase | Qué falta | ¿Corre? | Subsistema | Shim | Prio |
|---|---|---|---|---|---|---|
| ICClose | STUB | Nada que cerrar | no (0/1) | captura de video | x86_shims_win32_ui.cpp:1439 | B |
| ICCompressorFree | STUB | Nada que liberar | no (0/1) | captura de video | x86_shims_win32_ui.cpp:1461 | B |
| ICGetInfo | STUB | 0 | no (0/1) | captura de video | x86_shims_win32_ui.cpp:1446 | B |
| ICOpen | STUB | 0 = sin códec | no (0/1) | captura de video | x86_shims_win32_ui.cpp:1435 | B |
| ICSendMessage | STUB | 0 | no (0/1) | captura de video | x86_shims_win32_ui.cpp:1442 | B |
| ICSeqCompressFrame | STUB | NULL | no (0/1) | captura de video | x86_shims_win32_ui.cpp:1457 | B |
| ICSeqCompressFrameEnd | STUB | Nada | no (0/1) | captura de video | x86_shims_win32_ui.cpp:1454 | B |
| ICSeqCompressFrameStart | STUB | FALSE | no (0/1) | captura de video | x86_shims_win32_ui.cpp:1450 | B |

### ole32.dll (7)

| Función | Clase | Qué falta | ¿Corre? | Subsistema | Shim | Prio |
|---|---|---|---|---|---|---|
| CoCreateGuid | FIEL | — | no (0/1) | COM | x86_shims_win32_ui.cpp:1379 | — |
| CoCreateInstance | PARCIAL | Solo DxDiag; el resto da E_NOINTERFACE (Windows da REGDB_E_CLASSNOTREG 0x80040154) | sí (1/4) | COM: DxDiag real; DirectShow (0x10b5470, 0x10b62e8, 0x10b688c) y acceso directo .lnk (0x41fc13) | x86_shims_dxdiag.cpp:224 | B |
| CoInitialize | PARCIAL | S_OK siempre; la segunda vez debe dar S_FALSE | sí (1/2) | COM | x86_shims_win32_ui.cpp:500 | C |
| CoTaskMemFree | STUB | No libera (fuga pequeña; no corre) | no (0/3) | COM | x86_shims_win32_ui.cpp:531 | C |
| CoUninitialize | FIEL | — | sí (1/1) | COM | x86_shims_win32_ui.cpp:522 | — |
| IIDFromString | STUB | Escribe un GUID en ceros y S_OK. Hay que devolver el real junto con DxDiag y GetAdapterIdentifier | sí (1/1) | COM: identificador de la GPU (0x6b2251, corre) | x86_shims_win32_ui.cpp:1390 | B |
| StringFromGUID2 | STUB | Siempre "{00000000-…}": coincide con IIDFromString solo porque ambos son ceros | sí (1/1) | COM: identificador de la GPU (0x6afb57, corre) | x86_shims_win32_ui.cpp:1396 | B |

### OLEAUT32.dll (4)

| Función | Clase | Qué falta | ¿Corre? | Subsistema | Shim | Prio |
|---|---|---|---|---|---|---|
| SysReAllocString | PARCIAL | No libera el BSTR anterior | no (0/1) | COM (DxDiag/DirectShow) | x86_shims_kernel_misc.cpp:450 | B |
| SysStringLen | FIEL | — | no (0/2) | COM | x86_shims_win32_ui.cpp:1184 | — |
| VariantClear | PARCIAL | No libera el BSTR | sí (1/1) | COM (DxDiag) | x86_shims_win32_ui.cpp:1195 | B |
| VariantCopy | PARCIAL | Copia el puntero del BSTR en vez de duplicarlo; arreglarla junto con VariantClear o habría doble liberación | sí (2/2) | COM (DxDiag) | x86_shims_win32_ui.cpp:1200 | B |

### SHELL32.dll (4)

| Función | Clase | Qué falta | ¿Corre? | Subsistema | Shim | Prio |
|---|---|---|---|---|---|---|
| SHGetMalloc | STUB | IMalloc falso: Alloc y Realloc devuelven NULL | no (0/1) | carpetas especiales (Win9x) | x86_shims_win32_ui.cpp:1343 | B |
| SHGetPathFromIDListA | PARCIAL | Solo Documentos y AppData\Local: escritorio, fuentes, temporales, etc. caen en Documentos | no (0/1) | carpetas especiales | x86_shims_win32_ui.cpp:1251 | B |
| SHGetSpecialFolderLocation | PARCIAL | PIDL propio con el CSIDL; CSIDL inválido no falla | no (0/1) | carpetas especiales | x86_shims_win32_ui.cpp:1242 | B |
| ShellExecuteA | STUB | 33 = éxito sin abrir nada; debería abrir http(s) en el navegador del Mac o devolver SE_ERR_NOASSOC | no (0/4) | abrir enlaces web (4 sitios: 0x5e83c6, 0x86ea01, 0x86f2c8, 0x8eeb88) | x86_shims_win32_ui.cpp:1373 | B |

### USER32.dll (84)

| Función | Clase | Qué falta | ¿Corre? | Subsistema | Shim | Prio |
|---|---|---|---|---|---|---|
| AdjustWindowRectEx | STUB | TRUE sin cambiar el rect; coherente con una ventana sin borde (cliente = ventana) | sí (1/2) | ventana | x86_shims_win32_ui.cpp:1845 | C |
| BeginPaint | FIEL | — | sí (1/1) | ventana | x86_shims_win32_wnd.cpp:529 | — |
| ChangeClipboardChain | STUB | TRUE sin cadena | sí (1/1) | portapapeles | x86_shims_win32_ui.cpp:1631 | B |
| CharLowerBuffA | FIEL | — | no (0/1) | texto | x86_shims_win32_ui.cpp:1749 | — |
| CharUpperBuffA | FIEL | — | no (0/1) | texto | x86_shims_win32_ui.cpp:1736 | — |
| ClientToScreen | FIEL | Hecha en shims-lote-s2 | sí (1/3) | ratón | x86_shims_win32_wnd.cpp:481 | — |
| CloseClipboard | STUB | TRUE sin portapapeles | no (0/2) | portapapeles: copiar y pegar texto (0x10bf2c6, 0x10bf5d8) | x86_shims_win32_ui.cpp:1468 | B |
| CreateCursor | STUB | Handle fijo 0x6B02; no corre (excluido: rama de cursor) | no (0/1) | cursor | x86_shims_win32_ui.cpp:1926 | C |
| CreateIconIndirect | PARCIAL | Sin imagen si los bitmaps no vienen de GetIconInfo (excluido: rama de cursor) | no (0/1) | cursor / ícono | x86_shims_win32_ui.cpp:1575 | C |
| CreateWindowExA | PARCIAL | No envía WM_NCCREATE/WM_CREATE (a propósito); clase inexistente no falla | sí (2/3) | ventana | x86_shims_win32_wnd.cpp:289 | B |
| DefWindowProcA | PARCIAL | WM_CLOSE marca destruida sin WM_DESTROY; faltan WM_SETTEXT/GETTEXT, WM_SYSCOMMAND, WM_SETCURSOR, WM_WINDOWPOSCHANGED → WM_SIZE/WM_MOVE | sí (1/6) | ventana | x86_shims_win32_wnd.cpp:566 | B |
| DestroyCursor | FIEL | — | sí (1/4) | cursor | x86_shims_win32_ui.cpp:1531 | — |
| DestroyWindow | PARCIAL | Sin WM_DESTROY/WM_NCDESTROY, no destruye hijas ni sus timers | sí (2/3) | ventana (corre al salir) | x86_shims_win32_wnd.cpp:317 | B |
| DispatchMessageA | FIEL | — | sí (2/3) | ventana | x86_shims_win32_wnd.cpp:644 | — |
| EmptyClipboard | STUB | TRUE sin vaciar nada | no (0/1) | portapapeles | x86_shims_win32_ui.cpp:1468 | B |
| EndPaint | FIEL | — | sí (1/1) | ventana | x86_shims_win32_wnd.cpp:544 | — |
| EqualRect | FIEL | — | no (0/1) | UI | x86_shims_win32_ui.cpp:1639 | — |
| FillRect | STUB | TRUE sin pintar; lo tapa Direct3D | sí (1/4) | fondo GDI (0x694959) | x86_shims_win32_ui.cpp:1812 | C |
| GetActiveWindow | FIEL | — | sí (1/1) | ventana (rama teclado) | x86_shims_win32_wnd.cpp:698 | — |
| GetAncestor | PARCIAL | Siempre la ventana principal, aunque el hwnd sea otro o inválido | sí (2/2) | ventana | x86_shims_win32_ui.cpp:1700 | C |
| GetAsyncKeyState | FIEL | — | sí (1/1) | teclado (excluido) | x86_shims_win32_wnd.cpp:682 | — |
| GetClassInfoA | STUB | TRUE sin llenar: el llamador cree que la clase ya existe y no la registra | no (0/1) | ventanas secundarias | x86_shims_win32_ui.cpp:1812 | B |
| GetClientRect | FIEL | — | sí (2/6) | ventana | x86_shims_win32_wnd.cpp:439 | — |
| GetClipboardData | STUB | NULL: pegar texto en un nombre o biografía no hace nada | no (0/2) | portapapeles: pegar | x86_shims_win32_ui.cpp:1519 | B |
| GetCursorInfo | PARCIAL | Posición fija (512,384) | sí (1/1) | entropía (excluido: cursor) | x86_shims_win32_ui.cpp:1551 | C |
| GetCursorPos | FIEL | Hecha en shims-lote-s2 | no (0/1) | ratón | x86_shims_win32_wnd.cpp:467 | — |
| GetDC | STUB | HDC único sin cuenta de referencias; suficiente sin GDI real | sí (1/6) | GDI | x86_shims_win32_ui.cpp:1608 | C |
| GetDesktopWindow | STUB | Devuelve la ventana del juego, no el escritorio | no (0/1) | GDI / captura | x86_shims_win32_ui.cpp:1473 | B |
| GetForegroundWindow | FIEL | — | sí (1/1) | ventana | x86_shims_win32_wnd.cpp:698 | — |
| GetIconInfo | PARCIAL | Para un ícono desconocido da éxito con ceros (excluido: cursor) | no (0/1) | cursor | x86_shims_win32_ui.cpp:1707 | C |
| GetKeyState | FIEL | — | sí (2/3) | teclado (excluido) | x86_shims_win32_wnd.cpp:676 | — |
| GetKeyboardLayout | PARCIAL | 0x04090409 fijo | sí (1/1) | teclado (excluido) | x86_shims_win32_ui.cpp:1516 | C |
| GetSysColor | STUB | Un solo color; no visible | sí (1/1) | GDI | x86_shims_win32_ui.cpp:1611 | C |
| GetSysColorBrush | STUB | Handle fijo | sí (1/1) | GDI | x86_shims_win32_ui.cpp:1615 | C |
| GetSystemMetrics | PARCIAL | Faltan SM_CXVIRTUALSCREEN/SM_CYVIRTUALSCREEN (78/79), SM_SWAPBUTTON real, SM_CXDOUBLECLK, SM_MOUSEWHEELPRESENT: dan 0 | no (0/6) | detección de pantalla, botones del ratón (SM_SWAPBUTTON) | x86_shims_win32_ui.cpp:1481 | B |
| GetWindowLongA | FIEL | — | sí (3/5) | ventana | x86_shims_win32_wnd.cpp:351 | — |
| GetWindowPlacement | STUB | 1024×768 fijo en (0,0), showCmd normal | no (0/1) | ventana (multimonitor) | x86_shims_win32_ui.cpp:1657 | B |
| GetWindowRect | FIEL | — | no (0/2) | ventana | x86_shims_win32_wnd.cpp:439 | — |
| GetWindowThreadProcessId | STUB | pid 1000 / tid 1001 fijos (correctos para la ventana principal) | no (0/1) | ventana | x86_shims_win32_ui.cpp:1731 | C |
| IntersectRect | FIEL | — | no (0/2) | UI | x86_shims_win32_ui.cpp:1801 | — |
| InvalidateRect | PARCIAL | Todo o nada (sin región parcial); coherente con un juego que redibuja completo | sí (2/3) | ventana | x86_shims_win32_wnd.cpp:497 | C |
| IsClipboardFormatAvailable | STUB | FALSE siempre | no (0/1) | portapapeles | x86_shims_win32_ui.cpp:1519 | B |
| IsIconic | STUB | FALSE fijo: el juego nunca sabe que está minimizado y sigue simulando y dibujando | sí (1/3) | ventana minimizada (0x6949b0) | x86_shims_win32_ui.cpp:1519 | B |
| IsWindow | FIEL | — | no (0/2) | ventana | x86_shims_win32_wnd.cpp:325 | — |
| IsZoomed | STUB | FALSE fijo | sí (1/1) | ventana maximizada (0x6949d0) | x86_shims_win32_ui.cpp:1519 | B |
| KillTimer | FIEL | — | sí (1/1) | ventana | x86_shims_win32_wnd.cpp:796 | — |
| LoadCursorA | FIEL | — | sí (1/2) | cursor (excluido) | x86_shims_win32_ui.cpp:1692 | — |
| LoadCursorFromFileA | FIEL | — | sí (1/1) | cursor (excluido) | x86_shims_win32_ui.cpp:1598 | — |
| LoadIconA | STUB | Handle fijo; el ícono lo pone macOS | no (0/2) | ícono de ventana | x86_shims_win32_ui.cpp:1688 | C |
| LoadImageA | PARCIAL | Archivos reales; recursos y mapas de bits dan un handle ficticio | no (0/2) | cursor / ícono (excluido) | x86_shims_win32_ui.cpp:1903 | C |
| MessageBoxA | FIEL | Diálogo nativo | no (0/6) | diálogos | x86_shims_kernel.cpp:753 | — |
| MoveWindow | PARCIAL | No envía WM_SIZE ni WM_MOVE: tras cambiar la resolución el juego no recibe el tamaño nuevo por mensaje | sí (1/1) | ventana: cambio de tamaño (0x695391, opciones de resolución) | x86_shims_win32_wnd.cpp:426 | A |
| OffsetRect | FIEL | — | no (0/1) | UI | x86_shims_win32_ui.cpp:1790 | — |
| OpenClipboard | STUB | TRUE sin abrir nada | no (0/2) | portapapeles | x86_shims_win32_ui.cpp:1526 | B |
| PeekMessageA | PARCIAL | MSG.pt en (0,0) y MSG.time sin la base de 10.000 ms de GetTickCount (10 s de diferencia) | sí (2/3) | bucle de mensajes | x86_shims_win32_wnd.cpp:606 | B |
| PostMessageA | FIEL | — | sí (1/2) | ventana | x86_shims_win32_wnd.cpp:588 | — |
| PostQuitMessage | FIEL | — | sí (1/1) | salida | x86_shims_win32_wnd.cpp:598 | — |
| RegisterClassA | PARCIAL | Registrar dos veces la misma clase no da ERROR_CLASS_ALREADY_EXISTS; atom fijo por orden | sí (1/2) | ventana | x86_shims_win32_wnd.cpp:258 | C |
| RegisterClassExA | PARCIAL | Igual | sí (1/1) | ventana | x86_shims_win32_wnd.cpp:258 | C |
| RegisterWindowMessageA | PARCIAL | Un id nuevo por llamada, aunque el nombre se repita | sí (1/1) | instancia única (0xee2e98) | x86_shims_win32_ui.cpp:1492 | B |
| ReleaseCapture | STUB | TRUE sin estado ni WM_CAPTURECHANGED | sí (1/3) | ratón: arrastrar (3 sitios) | x86_shims_win32_ui.cpp:1468 | B |
| ReleaseDC | STUB | TRUE | sí (1/6) | GDI | x86_shims_win32_ui.cpp:1631 | C |
| ScreenToClient | FIEL | Hecha en shims-lote-s2 | sí (1/2) | ratón | x86_shims_win32_wnd.cpp:481 | — |
| SendMessageA | FIEL | — | no (0/2) | ventana | x86_shims_win32_wnd.cpp:552 | — |
| SetActiveWindow | PARCIAL | Sin WM_ACTIVATE ni WM_SETFOCUS | sí (1/1) | ventana | x86_shims_win32_wnd.cpp:710 | B |
| SetCapture | STUB | Devuelve la ventana principal en vez de la captura anterior y no captura: al soltar fuera de la ventana se puede perder el botón arriba (depende de que SDL capture) | sí (1/3) | ratón: arrastrar (0x69566f, corre) | x86_shims_win32_ui.cpp:1619 | B |
| SetClipboardData | STUB | Devuelve el handle como éxito y no copia nada | no (0/4) | portapapeles: copiar (CF_TEXT y CF_UNICODETEXT) | x86_shims_win32_ui.cpp:1670 | B |
| SetClipboardViewer | STUB | 0 sin registrar; nunca llega WM_DRAWCLIPBOARD, así que el juego no sabe si hay algo para pegar | sí (1/1) | portapapeles (0x10bfb2f, corre) | x86_shims_win32_ui.cpp:1519 | B |
| SetCursor | FIEL | — | sí (1/2) | cursor (excluido) | x86_shims_win32_ui.cpp:1565 | — |
| SetCursorPos | STUB | TRUE sin mover el puntero | no (0/1) | ratón: recolocar (0x72e7e4) | x86_shims_win32_ui.cpp:1631 | B |
| SetRect | FIEL | — | no (0/3) | UI | x86_shims_win32_ui.cpp:1866 | — |
| SetTimer | FIEL | — | sí (1/1) | ventana | x86_shims_win32_wnd.cpp:777 | — |
| SetWindowLongA | FIEL | — | sí (4/5) | ventana | x86_shims_win32_wnd.cpp:359 | — |
| SetWindowPos | PARCIAL | Sin WM_WINDOWPOSCHANGED/WM_MOVE; no hay orden Z | sí (2/3) | ventana | x86_shims_win32_wnd.cpp:399 | B |
| SetWindowTextA | STUB | TRUE sin cambiar; el título lo pone la app | sí (1/2) | título de ventana | x86_shims_win32_ui.cpp:1631 | C |
| ShowCursor | FIEL | — | sí (2/4) | cursor (excluido) | x86_shims_win32_ui.cpp:1509 | — |
| ShowWindow | PARCIAL | SW_MINIMIZE/SW_MAXIMIZE/SW_RESTORE solo cambian visible, sin estado minimizado ni llegar al host | sí (3/4) | ventana | x86_shims_win32_wnd.cpp:374 | B |
| SystemParametersInfoA | STUB | Solo llena SPI_GETWORKAREA; lo demás da TRUE sin escribir. La rueda se queda en 1 línea por paso (el valor inicial del juego) en vez de 3 (por defecto en Windows) | sí (5/11) | rueda del ratón (0x695597, SPI_GETWHEELSCROLLLINES), teclas especiales | x86_shims_win32_ui.cpp:1883 | A |
| TranslateMessage | FIEL | — | sí (2/3) | teclado (excluido) | x86_shims_win32_wnd.cpp:667 | — |
| UnregisterClassA | PARCIAL | No borra la entrada "#atom" | sí (1/1) | ventana | x86_shims_win32_wnd.cpp:278 | C |
| UpdateWindow | FIEL | — | sí (2/2) | ventana | x86_shims_win32_wnd.cpp:515 | — |
| ValidateRect | FIEL | — | no (0/1) | ventana | x86_shims_win32_wnd.cpp:508 | — |
| WaitMessage | FIEL | — | no (0/2) | bucle de mensajes | x86_shims_win32_wnd.cpp:633 | — |
| wsprintfA | PARCIAL | Sin '-', '#', precisión, %I64, %S/%C ni %ls; %c con 0; sin límite de 1024 | sí (1/4) | texto | x86_shims_kernel.cpp:783 | B |

### VERSION.dll (3)

| Función | Clase | Qué falta | ¿Corre? | Subsistema | Shim | Prio |
|---|---|---|---|---|---|---|
| GetFileVersionInfoA | STUB | FALSE sin leer VS_VERSIONINFO ni SetLastError | no (0/1) | versión de un archivo (0xeb88bb) | x86_shims_kernel.cpp:266 | B |
| GetFileVersionInfoSizeA | STUB | 0 siempre: el juego no ve la versión de ningún exe ni DLL | sí (1/1) | versión de un archivo (0xeb88f0, corre) | x86_shims_kernel.cpp:250 | B |
| VerQueryValueA | STUB | FALSE | no (0/1) | versión de un archivo | x86_shims_kernel.cpp:280 | B |

### WINMM.dll (12)

| Función | Clase | Qué falta | ¿Corre? | Subsistema | Shim | Prio |
|---|---|---|---|---|---|---|
| mmioAdvance | PARCIAL | No corre (el juego usa su propio lector) | no (0/1) | audio RIFF | x86_shims_winmm_mmio.cpp:230 | C |
| mmioAscend | FIEL | — | no (0/1) | audio RIFF | x86_shims_winmm_mmio.cpp:205 | — |
| mmioClose | FIEL | — | no (0/1) | audio RIFF | x86_shims_winmm_mmio.cpp:125 | — |
| mmioDescend | FIEL | — | no (0/2) | audio RIFF | x86_shims_winmm_mmio.cpp:165 | — |
| mmioGetInfo | FIEL | — | no (0/1) | audio RIFF | x86_shims_winmm_mmio.cpp:218 | — |
| mmioOpenA | PARCIAL | Solo lectura | no (0/1) | audio RIFF | x86_shims_winmm_mmio.cpp:101 | C |
| mmioRead | FIEL | — | no (0/1) | audio RIFF | x86_shims_winmm_mmio.cpp:137 | — |
| mmioSeek | FIEL | — | no (0/2) | audio RIFF | x86_shims_winmm_mmio.cpp:150 | — |
| mmioSetInfo | FIEL | — | no (0/1) | audio RIFF | x86_shims_winmm_mmio.cpp:241 | — |
| timeBeginPeriod | FIEL | Resolución de 1 ms ya asegurada | sí (1/1) | reloj | x86_shims_win32_ui.cpp:873 | — |
| timeEndPeriod | FIEL | — | sí (1/1) | reloj | x86_shims_win32_ui.cpp:876 | — |
| timeGetTime | FIEL | — | sí (2/2) | reloj | x86_shims_win32_ui.cpp:869 | — |

### WS2_32.dll (27)

| Función | Clase | Qué falta | ¿Corre? | Subsistema | Shim | Prio |
|---|---|---|---|---|---|---|
| WSAAsyncSelect | STUB | 0 sin eventos; los servidores de EA ya no existen | no (0/1) | red | x86_shims_win32_ui.cpp:1134 | C |
| WSACleanup | FIEL | — | sí (1/1) | red | x86_shims_win32_ui.cpp:759 | — |
| WSAGetLastError | FIEL | — | no (0/1) | red | x86_shims_win32_ui.cpp:762 | — |
| WSASetLastError | FIEL | — | no (0/1) | red | x86_shims_win32_ui.cpp:765 | — |
| WSAStartup | FIEL | — | sí (1/1) | red | x86_shims_win32_ui.cpp:744 | — |
| __WSAFDIsSet | STUB | 0 | no (0/1) | red | x86_shims_win32_ui.cpp:782 | C |
| accept | STUB | WSAEWOULDBLOCK | no (0/1) | red | x86_shims_win32_ui.cpp:813 | C |
| bind | STUB | 0 = éxito fingido | no (0/1) | red | x86_shims_win32_ui.cpp:776 | C |
| closesocket | STUB | 0 | no (0/1) | red | x86_shims_win32_ui.cpp:773 | C |
| connect | STUB | 0 = conexión fingida; lo honesto es WSAENETUNREACH. No se llega porque gethostbyname falla | no (0/1) | red | x86_shims_win32_ui.cpp:776 | C |
| gethostbyname | STUB | WSAHOST_NOT_FOUND: honesto, corta el camino | no (0/1) | red | x86_shims_win32_ui.cpp:863 | C |
| gethostname | PARCIAL | "sims2-mac" fijo | no (0/1) | red | x86_shims_win32_ui.cpp:854 | C |
| getpeername | STUB | 0 sin llenar | no (0/1) | red | x86_shims_win32_ui.cpp:776 | C |
| getsockname | STUB | 0 sin llenar | no (0/1) | red | x86_shims_win32_ui.cpp:776 | C |
| getsockopt | STUB | 0 sin llenar | no (0/1) | red | x86_shims_win32_ui.cpp:788 | C |
| inet_addr | PARCIAL | Solo a.b.c.d | no (0/1) | red | x86_shims_win32_ui.cpp:829 | C |
| inet_ntoa | FIEL | — | no (0/1) | red | x86_shims_win32_ui.cpp:843 | — |
| ioctlsocket | STUB | 0 sin llenar | no (0/1) | red | x86_shims_win32_ui.cpp:776 | C |
| listen | STUB | 0 | no (0/1) | red | x86_shims_win32_ui.cpp:782 | C |
| recv | STUB | WSAEWOULDBLOCK | no (0/1) | red | x86_shims_win32_ui.cpp:805 | C |
| recvfrom | STUB | WSAEWOULDBLOCK | no (0/1) | red | x86_shims_win32_ui.cpp:809 | C |
| select | STUB | 0 = nada listo | no (0/1) | red | x86_shims_win32_ui.cpp:788 | C |
| send | STUB | Finge haber enviado todo | no (0/1) | red | x86_shims_win32_ui.cpp:794 | C |
| sendto | STUB | Finge haber enviado todo | no (0/1) | red | x86_shims_win32_ui.cpp:799 | C |
| setsockopt | STUB | 0 | no (0/1) | red | x86_shims_win32_ui.cpp:788 | C |
| shutdown | STUB | 0 | no (0/1) | red | x86_shims_win32_ui.cpp:782 | C |
| socket | STUB | Handle ficticio | no (0/1) | red | x86_shims_win32_ui.cpp:769 | C |

## 2. Funciones resueltas con GetProcAddress

Dos objetos del motor guardan los punteros W del sistema de archivos: `0x1478d80` (constructor `0x41dd48`) y `0x1478db4` (constructor `0x420f0e`); por ellos pasan casi todas las operaciones de archivo reales, no por las importaciones A. Los nombres del paquete `.securom`/`Sitext` (named pipes, `GetAdaptersInfo`, `OpenProcess`, `Reg*` A, `SHGetFolderPathA`, `SetCurrentDirectoryA`...) pertenecen a las DLL de protección embebidas (paul.dll, drm_dyndata, CmdLineExt): se listan como C y no se tocan por regla del proyecto.

| Función | Clase | Qué falta | ¿Corre? | Subsistema | Shim | Prio |
|---|---|---|---|---|---|---|
| FlsAlloc | PARCIAL | Índice global; guarda el callback sin usarlo (_freefls nunca corre al morir un hilo) | sí | CRT: datos por hilo (_getptd) | x86_shims_kernel.cpp:1119 | A |
| FlsFree | STUB | TRUE: no libera el índice ni llama al callback | no visto | CRT: datos por hilo | x86_shims_kernel.cpp:1124 | A |
| FlsGetValue | PARCIAL | Los valores son GLOBALES, no por hilo: todos los hilos del juego comparten el _tiddata del CRT (errno, _curexception, strtok, locale). 70 M de llamadas por sesión | sí | CRT: datos por hilo | x86_shims_kernel.cpp:1127 | A |
| FlsSetValue | PARCIAL | Igual: el último hilo creado pisa el puntero de los demás y al terminar lo libera | sí | CRT: datos por hilo | x86_shims_kernel.cpp:1132 | A |
| InitializeCriticalSectionAndSpinCount | PARCIAL | Como InitializeCriticalSection | sí | CRT / hilos | x86_shims_kernel.cpp:648 | B |
| IsDebuggerPresent | FIEL | — | sí | diagnóstico | x86_shims_kernel.cpp:435 | — |
| CreateFileW | PARCIAL | Como CreateFileA; acepta >4096 sin error | sí | archivos (es la ruta normal del juego, 0x41fe5d) | x86_shims_kernel.cpp:220 | B |
| CopyFileW | FIEL | — | sí (log) | guardar | x86_shims_kernel.cpp:1686 | — |
| MoveFileExW | FIEL | — | sí (log) | guardar: reemplazo del paquete | x86_shims_kernel.cpp:1670 | — |
| FindFirstFileW | PARCIAL | Como FindFirstFileA | sí | archivos | x86_shims_kernel.cpp:2449 | B |
| FindNextFileW | PARCIAL | Como FindFirstFileA | sí (0x421470) | archivos | x86_shims_kernel.cpp:2477 | B |
| DeleteFileW | FIEL | — | sí (0x420605) | guardar | x86_shims_kernel.cpp:1659 | — |
| GetFileAttributesW | PARCIAL | Como GetFileAttributesA | sí (0x4202f5) | archivos | x86_shims_kernel.cpp:1597 | B |
| SetFileAttributesW | STUB | Solo comprueba que existe; además trunca la ruta a 1 byte por carácter (no UTF-8): falla con nombres no ASCII | no visto | archivos | x86_shims_kernel.cpp:1631 | B |
| GetLongPathNameA | PARCIAL | Devuelve la entrada: no comprueba que exista ni corrige mayúsculas | no | archivos | x86_shims_kernel.cpp:2551 | B |
| GetLongPathNameW | PARCIAL | Igual | no | archivos | x86_shims_kernel.cpp:2561 | B |
| GetTempPathW | PARCIAL | C:\Temp\ fijo | no | temporales | x86_shims_kernel.cpp:1422 | B |
| GetDiskFreeSpaceExW | STUB | 50 GB fijos | sí (0x420ca5) | guardar: espacio en disco | x86_shims_kernel.cpp:2580 | B |
| CreateDirectoryW | FIEL | — | sí (0x421d67) | guardar | x86_shims_kernel.cpp:1465 | — |
| RemoveDirectoryW | FIEL | — | no | archivos | x86_shims_kernel.cpp:3346 | — |
| GetWindowsDirectoryW | FIEL | — | no | rutas | x86_shims_kernel.cpp:2224 | — |
| SHGetFolderPathW | PARCIAL | APPDATA (0x1A) y LOCAL_APPDATA (0x1C) dan Local; todo lo demás (escritorio, fuentes, Windows, Program Files) cae en Documentos; sin E_INVALIDARG ni creación de carpeta | la dirección se comprueba, la llamada no | carpetas especiales | x86_shims_win32_ui.cpp:1272 | B |
| GetModuleFileNameW | FIEL | — | sí | módulos | x86_guest_modules.cpp:776 | — |
| GetProcessTimes | STUB | Ver la tabla estática | sí | medidor de CPU | x86_shims_kernel.cpp:1828 | B |
| GetProcessMemoryInfo | STUB | 64 MB fijos; el resto en cero | no | diagnóstico de memoria | x86_shims_kernel.cpp:2979 | B |
| EnumDisplayMonitors | FIEL | — | se resuelve; el juego no llama | multimon.h | x86_shims_win32_ui.cpp:2264 | — |
| MonitorFromPoint | PARCIAL | Siempre el monitor 1 (ignora MONITOR_DEFAULTTONULL) | se resuelve | multimon.h | x86_shims_win32_ui.cpp:2298 | C |
| MonitorFromRect | PARCIAL | Igual | se resuelve | multimon.h | x86_shims_win32_ui.cpp:2251 | C |
| MonitorFromWindow | PARCIAL | Igual | se resuelve | multimon.h | x86_shims_win32_ui.cpp:2251 | C |
| GetMonitorInfoA | PARCIAL | rcWork = rcMonitor (ignora Dock y barra de menús) | se resuelve y se usa en 0x687e80 | tamaño de ventana | x86_shims_win32_ui.cpp:2221 | B |
| EnumDisplayDevicesA | PARCIAL | Un solo adaptador; DeviceID y DeviceKey vacíos | se resuelve | multimon.h | x86_shims_win32_ui.cpp:2279 | C |
| DirectDrawCreate | FIEL | Puente DirectDraw propio (x86_ddraw.cpp) | no (0x6d86ae) | detección de pantalla, medición | — | — |
| ImmDisableTextFrameService | FIEL | — | sí | IME | x86_shims_win32_ui.cpp:1207 | — |
| NvCplGetDataInt | FIEL | FALSE a propósito | sí | detección de GPU | x86_shims_kernel.cpp:2912 | — |
| NvCplSetDataInt | FIEL | FALSE a propósito | sí | detección de GPU | x86_shims_kernel.cpp:2912 | — |
| Direct3DShaderValidatorCreate9 | FIEL | otra sesión | sí | D3DX | x86_shims_dx.cpp:1503 | — |
| CryptAcquireContextA | PARCIAL | Éxito con handle fijo; proveedor, contenedor y banderas ignorados | no | entropía OpenSSL (0x1111db0) | x86_shims_win32_ui.cpp:974 | C |
| CryptGenRandom | FIEL | — | no | entropía OpenSSL | x86_shims_win32_ui.cpp:986 | — |
| CryptReleaseContext | FIEL | — | no | entropía OpenSSL | x86_shims_win32_ui.cpp:982 | — |
| GetCursorInfo | PARCIAL | Posición fija (excluido: cursor) | no | entropía OpenSSL | x86_shims_win32_ui.cpp:1551 | C |
| CoCreateInstance (ole32 por GPA) | PARCIAL | Ver la tabla estática: acceso directo .lnk no existe (E_NOINTERFACE) | no | leer .lnk (0x41fc13, 0x41e45e) | — | C |
| CorExitProcess | — | NULL: opcional del CRT | sí (se pregunta) | CRT salida | sin shim (NULL) | C |
| GetLastActivePopup | — | NULL: opcional del CRT | no | MessageBox del CRT | sin shim (NULL) | C |
| GetProcessWindowStation | — | NULL: opcional | no | MessageBox del CRT | sin shim (NULL) | C |
| GetUserObjectInformationA | — | NULL: opcional | no | MessageBox del CRT | sin shim (NULL) | C |
| GetQueueStatus | — | NULL: opcional | no | entropía OpenSSL | sin shim (NULL) | C |
| DebugSetMute | — | NULL: sin d3d9d.dll es lo normal | sí (se pregunta) | D3DX | sin shim (NULL) | C |
| D3DXDoNotMute | — | NULL: normal | sí (se pregunta) | D3DX | sin shim (NULL) | C |
| StackWalk | — | NULL: dbghelp ausente, normal (SymInitialize da FALSE a propósito) | sí (se pregunta) | volcado de pila | sin shim (NULL) | C |
| CreateToolhelp32Snapshot y 10 más (Heap32*, Process32First, Thread32*, Module32*, CloseToolhelp32Snapshot) | — | NULL: opcionales | no | entropía OpenSSL | sin shim (NULL) | C |
| NetStatisticsGet / NetApiBufferFree | — | NULL: opcionales | no | entropía OpenSSL | sin shim (NULL) | C |
| RasDialA y 6 más (Ras*) | — | NULL: marcado telefónico, se pregunta en 0x10e58ea | sí (se preguntan) | red (módem) | sin shim (NULL) | C |
| TrackMouseEvent | STUB | TRUE sin hacer nada: WM_MOUSELEAVE (0x2a3) nunca llega, así que el manejador del juego 0x695450 no corre y el estado del puntero (resaltado, desplazamiento por borde) se queda como si siguiera dentro de la ventana | sí (0x694fbe, TME_LEAVE) | ratón: salir de la ventana | x86_shims_win32_wnd.cpp:769 | A |
| TryEnterCriticalSection | FIEL | — | no visto | hilos | x86_shims_kernel.cpp:868 | — |
| SymInitialize / SymSetOptions / SymCleanup | PARCIAL | SymInitialize da FALSE a propósito (sin símbolos) | no visto | volcado de pila | — | C |

Con shim propio pero solo pedidos por los módulos de protección embebidos (C, no se tocan): `CompareFileTime`, `ConnectNamedPipe`/`CreateNamedPipeA`/`DisconnectNamedPipe`/`SetNamedPipeHandleState`, `CreateSemaphoreA`, `ReleaseSemaphore`, `CryptAcquireContextW`, `DuplicateHandle`, `FlushInstructionCache`, `GetAdaptersInfo`, `GetFileSizeEx`, `GetLogicalDrives`, `GetProcessAffinityMask`/`SetThreadAffinityMask`, `GetShortPathNameA`, `GetSystemDirectoryA`, `GetSystemTime`, `GetTempFileNameA` (siempre "tmp1.tmp"), `GetTokenInformation`, `IsValidSid`, `LoadLibraryExA/W`, `LocalLock`/`LocalUnlock`, `MoveFileExA`, `OpenFileMappingA/W`, `OpenProcess`, `RegCreateKeyA`, `RegDelete*`/`RegEnum*`/`RegQueryInfoKeyA` (stubs), `SHGetFolderPathA`, `SHGetSpecialFolderPathA`, `SetCurrentDirectoryA` (no mueve nada), `SetFilePointerEx`, `SetFocus`, `SetForegroundWindow`. Nota: no se pudo distinguir con certeza cuáles resuelve SecuROM en ejecución (su VM no deja sitios en la cobertura); la atribución sale de las secciones donde están las cadenas (`0x1b9…`-`0x1e6…`).


## 3. Interfaces COM

| Interfaz | Clase | Qué falta | ¿Corre? | Subsistema | Shim | Prio |
|---|---|---|---|---|---|---|
| IDirect3D9 / IDirect3DDevice9 / texturas / superficies / shaders / queries / estados | FIEL | No se evalúan aquí (otra sesión) | sí | video | x86_shims_dx.cpp:1170, x86_d3d9_bridge.cpp | — |
| IDirect3DShaderValidator9 | FIEL | No se evalúa aquí (otra sesión) | sí | D3DX | x86_shims_dx.cpp:1526 | — |
| IDirectSound | PARCIAL | DuplicateSoundBuffer devuelve el mismo objeto sin AddRef (dos buffers comparten posición y volumen, y el primer Release deja al otro colgado); QueryInterface limitado; el hwnd se ignora; Initialize y Compact sin efecto (bien) | sí | sonido | x86_shims_dx.cpp:874 | B |
| IDirectSoundBuffer | PARCIAL | GetCaps solo VOLUME|PAN|FREQUENCY (no refleja PRIMARYBUFFER, 3D, LOCSOFTWARE, GETCURRENTPOSITION2); Restore DS_OK y nunca hay BUFFERLOST (correcto en Mac); SetFormat acepta cualquier cosa; IID_IKsPropertySet (EAX) e IID_IDirectSoundNotify dan E_NOINTERFACE (válido: Windows sin EAX también) | sí | sonido | x86_shims_dx.cpp:460 | B |
| IDirectSound3DBuffer | PARCIAL | Posición, distancias y modo reales; SetVelocity y conos sin efecto (no se probó si el juego los usa) | no se midió por método | sonido 3D | x86_shims_dx.cpp:381 | B |
| IDirectSound3DListener | PARCIAL | SetDopplerFactor, SetAllParameters, GetAllParameters y los demás getters devuelven DS_OK sin llenar; QueryInterface escribe NULL | no se midió por método | sonido 3D | x86_shims_dx.cpp:193-260 | B |
| IDxDiagProvider | FIEL | Solo acepta Initialize y GetRootContainer, como la usa el juego | sí | memoria de video | x86_shims_dxdiag.cpp | — |
| IDxDiagContainer | PARCIAL | QueryInterface acepta cualquier IID; el GUID de dispositivo se compara con ceros (ver IIDFromString) | sí | memoria de video | x86_shims_dxdiag.cpp | B |
| DirectDraw (por DirectDrawCreate) | FIEL | No corre; puente propio de otro juego | no | detección | x86_ddraw.cpp | — |
| Filtros DirectShow (IGraphBuilder, ISampleGrabber, NullRenderer; 0x10b5470, 0x10b62e8, 0x10b66a0) | STUB | CoCreateInstance da E_NOINTERFACE; el juego lo toma como códec ausente | no | video (reproductor o importador, sin identificar) | x86_shims_dxdiag.cpp | B |
| IMalloc (SHGetMalloc) | STUB | Vtable falsa: Alloc y Realloc devuelven NULL | no | carpetas especiales | x86_shims_win32_ui.cpp:1343 | B |
| IShellLink / IPersistFile (por CoCreateInstance) | STUB | No existen | no | leer .lnk (carpeta Descargas) | — | C |

## 4. Lotes de arreglo, por archivo fuente

Regla de paralelismo: un agente por archivo. Quedan fuera `win32_keyboard.*` (otra rama) y `win32_vfs.cpp`, mapeo de archivos, cursor y volumen (`shims-lote-s2`). Todos parten de integ-s2e + `shims-lote-s2` ya integrada: esa rama toca también `x86_shims_kernel.cpp` y `x86_shims_win32_wnd.cpp`, así que **integrarla antes de abrir los lotes K y W**. Los archivos nuevos evitan colisiones: sacar de `x86_shims_kernel.cpp` los bloques de locale y tiempo.

| Lote | Archivo | Qué arregla | Tamaño | Prio | Depende |
|---|---|---|---|---|---|
| **L1 Locale/idioma** | nuevo `x86_shims_locale.cpp` (se registra después de todos en `x86_hybrid.cpp`, así gana sin tocar los archivos viejos; los registros viejos se borran en una limpieza final) | `EnumSystemLocalesA` (con `CallGuest`), `GetLocaleInfoA/W` por LCID, `IsValidLocale`, `IsValidCodePage`, `GetACP`/`GetCPInfo` (abierto con Esteban), `CompareStringA/W` (ICU/CoreFoundation), `GetStringTypeA/W`, `LCMapStringA/W`, `GetDateFormatA`, `GetTimeFormatA`, `MultiByteToWideChar`/`WideCharToMultiByte` (páginas y búfer corto) | grande (16 funciones, ~700 líneas, pruebas con CRT) | A | — |
| **L2 Tiempo y fechas** | nuevo `x86_shims_time.cpp` (mismo método: se registra al final) | `FileTimeToSystemTime`, `SystemTimeToFileTime`, `FileTimeToLocalFileTime`, `LocalFileTimeToFileTime`, `SetFileTime`, `GetTimeZoneInformation`, `GetProcessTimes`; ayuda con fechas por archivo a `GetFileInformationByHandle`/`FindFirstFile` | mediano (7-9, ~250 líneas) | A | `SetFileTime` e información por handle necesitan API de `win32_vfs.cpp` (pedirla a `shims-lote-s2`) |
| **K Núcleo** | `x86_shims_kernel.cpp` | `Fls*`/`Tls*` por hilo con callback al morir el hilo, `GetFileType` real, `FlushFileBuffers` (llamar al VFS), `ExitProcess` con todos los hilos y código, `InitializeCriticalSection*`, `GetSystemInfo`, `VirtualProtect`/`VirtualQuery`, `GetCurrentDirectory`/`SetCurrentDirectory`/`GetFullPathName`/`GetLongPathName`, `GetTempPath*`, `GetDiskFreeSpaceEx*` (statvfs), `GetDriveType`, `SetThreadPriority`/`GetThreadPriority`, `GetCommandLine*`, `GlobalMemoryStatus`, `FormatMessageA`, `IsBad*Ptr`, `GetEnvironment*`, versión de archivo (`GetFileVersionInfo*`/`VerQueryValueA`), `wsprintfA`, `SetThreadExecutionState` | grande (~35; conviene partir en K1 = Fls + GetFileType + Flush + salida, K2 = rutas/disco, K3 = resto) | A en K1, B en K2/K3 | shims-lote-s2 integrada; `FindFirstFile*`, atributos y share mode van en la rama VFS |
| **S Sincronización** | `x86_shims_sync.cpp` (+ `CloseHandle` en kernel.cpp: coordinar con K) | Destrucción de objetos con conteo de handles, `WAIT_ABANDONED`, `PulseEvent` real, `SetEvent`/`ResetEvent` con handle inválido | mediano (6-7, ~200 líneas) | B | CloseHandle lo edita el lote K; S solo expone la función |
| **W Ventana** | `x86_shims_win32_wnd.cpp` | `MoveWindow`/`SetWindowPos` con `WM_SIZE`/`WM_MOVE`, `DestroyWindow` con `WM_DESTROY`/`WM_NCDESTROY`, `DefWindowProcA`, `PeekMessageA` (`MSG.pt`, `MSG.time`), `GetWindowPlacement`, `IsIconic`/`IsZoomed`, `SetCapture`/`ReleaseCapture`, `GetAncestor`, `RegisterWindowMessageA`, `TrackMouseEvent` + `WM_MOUSELEAVE` desde el host, `SetActiveWindow`, `ShowWindow` minimizar, `GetClassInfoA`, `CreateWindowExA`, `GetDesktopWindow`, `SetCursorPos` | grande (~18, ~450 líneas) | A (MoveWindow, TrackMouseEvent), B | varias hoy están en `x86_shims_win32_ui.cpp`: registrarlas aquí gana (wnd va después) y U no las toca. Cuidado: la rama de cursor toca este archivo; hacer la captura y `SetCursorPos` al final |
| **U UI varios** | `x86_shims_win32_ui.cpp` | `SystemParametersInfoA` (rueda, teclas especiales), `GetSystemMetrics`, portapapeles real (NSPasteboard: `OpenClipboard`, `EmptyClipboard`, `Get/SetClipboardData`, `SetClipboardViewer`, formato), `ShellExecuteA` (solo http(s), con log), `SHGet*` carpetas, `CreateDIBSection` y GDI de captura (tamaño real) o fallo honesto, `SHGetMalloc`, `IIDFromString`/`StringFromGUID2` (con DxDiag), `Imm*` (decidir con Esteban), AVI/IC (escritor AVI real o fallo documentado), `VariantClear`/`VariantCopy` (juntas), `GetObjectA` | grande (~45 si se hace todo; U1 = SPI + métricas + portapapeles + GUID ≈ 15 funciones; U2 = GDI/AVI/IME/Shell) | A (SPI), B | U2 solo si se pide la función; GUID coordinar con DxDiag y `GetAdapterIdentifier` (sesión D3D9) |
| **M Misceláneos del núcleo** | `x86_shims_kernel_misc.cpp` | `SysReAllocString`, `GetEnvironment*` coherente, `GetDiskFreeSpaceA`, `SetFileTime` (si no va en L2), `FindFirstChangeNotification` real con FSEvents (nuevo archivo `x86_shims_fswatch.mm`) | pequeño (5-6) | B | el vigilante de carpetas es un cambio de comportamiento: probar con Descargas |
| **D Audio/DxDiag** | `x86_shims_dx.cpp` (zona DirectSound) y `x86_shims_dxdiag.cpp` | `DuplicateSoundBuffer` propio, `GetCaps`, listener `Get*`/Doppler, GUID | pequeño (4-6) | B | `x86_shims_dx.cpp` lo toca la sesión de video: acordar o esperar |

Orden recomendado: **K1 → L2 → L1 → W/U1 (en paralelo) → S → K2/K3 → U2/M/D**. K1 y L2 son los de más impacto; L1 es el de más riesgo porque cambia orden, números y fechas en toda la UI: compararlo contra la referencia de Windows o Aspyr antes de integrar.

Trampas comunes: registrar un nombre en dos archivos gana el último (revisar `x86_hybrid.cpp:1157-1169`); los nombres de `IsLeafImport` (`x86_hybrid.cpp:717`) deben seguir siendo hojas: `FlsGetValue`/`FlsSetValue` pueden seguir si solo tocan el TEB; un cambio de comportamiento pide pruebas `ctest` y una corrida en vivo con permiso de Esteban.
