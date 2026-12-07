---
summary: How the Aspyr Mac release of The Sims 2 (1.2.5, x86_64, SDL 2.0.5) turns macOS keys into the engine's Windows-style key messages, what our host keyboard copies, and the game's full shortcut table (KEYD resources) with its Mac equivalents
tier: investigating
last_verified: 2026-12-02
review_by: 2027-03-02
sources:
  - publisher: Aspyr, The Sims 2 for Mac (com.aspyr.sims2.appstore 1.2.5), Contents/MacOS/Sims2XP_Exe, read statically (otool/objdump), never run
    url: file:///Applications/The%20Sims%202.app/Contents/MacOS/Sims2XP_Exe
  - publisher: Sims2EP9.exe (rld-s2mg build) decompiled with Ghidra
    url: file:///Users/eloboguerrero/Downloads/rld-s2mg/Sims2EP9.exe
  - publisher: EA, The Sims 2 Ultimate Collection, TSData/Res/UI/ui.package (KEYD resources 0xA2E3D533), read with a DBPF/QFS reader
    url: file:///Volumes/Teban%20SSD/Bottles/EA%20App/drive_c/Program%20Files/EA%20Games/The%20Sims%202%20Ultimate%20Collection/Fun%20with%20Pets/SP9/TSData/Res/UI/ui.package
---

# Teclado de The Sims 2 en Mac (Aspyr) frente al nuestro

Solo hechos de mapeo. No se copia código del binario de Aspyr.

## Cómo está hecho

- El puerto es el motor de Windows con una capa que imita Win32 y usa SDL 2.0.5 enlazado estático. No hay `keyDown:` ni `NSEvent` propios (la única subclase de `NSView` es la de Metal de SDL): los eventos llegan como `SDL_KEYDOWN/UP` y `SDL_TEXTINPUT`.
- Un filtro de eventos SDL traduce cada tecla a un mensaje de Windows y lo despacha al `WndProc` del motor.
- `WM_KEYDOWN` (0x100) / `WM_KEYUP` (0x101): `wParam` es el VK genérico (Shift, Ctrl y Alt sin lado), `lParam` es `scancode << 16 | 1`; con auto-repeat se añade el bit 30 (0x40000001) y en `KEYUP` los bits 30 y 31 (0xC0000001). El bit de extendido sale del scancode (arreglo de 16 bits, valores 0x1xx).
- Nunca genera `WM_SYSKEYDOWN/UP` ni `WM_SYSCHAR`, con Option o sin él (tampoco F10).
- `WM_CHAR` (0x102) solo sale de `SDL_TEXTINPUT`: una vez por unidad UTF-16, con el `lParam` del último `WM_KEYDOWN`. No hay `WM_CHAR` de control (Backspace 0x08, Tab, Enter, Esc, Ctrl+letra): esas teclas llegan solo como `WM_KEYDOWN`.
- El teclado del motor (`cRZKeyboard`) guarda 256 bytes por VK; los modificadores se leen de VK 0x10, 0x11, 0x12: Shift = 1, Ctrl = 2, Alt = 4. `GetAsyncKeyState` de los modificadores sale de `SDL_GetModState`: Shift = KMOD_SHIFT, Ctrl = KMOD_CTRL (solo Control real), Alt = KMOD_ALT (Option). Ningún camino mira KMOD_GUI.

## Tabla SDL scancode → VK (de la tabla maestra de 240 filas)

| Tecla Mac (nombre SDL) | VK | Nota |
|---|---|---|
| delete (Backspace, 42) | 0x08 | sin `WM_CHAR` |
| Fn+delete (forward delete, 76) | 0x2E | extendido |
| Fn+← → ↑ ↓ | 0x25 0x27 0x26 0x28 | las flechas son extendidas |
| Fn+↑ / Fn+↓ (PgUp 75 / PgDn 78) | 0x21 / 0x22 | |
| Fn+← / Fn+→ (Home 74 / End 77) | 0x24 / 0x23 | |
| help (Insert, 73) | 0x2D | |
| F1–F12 (58–69) | 0x70–0x7B | sin Fn si el sistema las deja pasar |
| F13, F14, F15 (SDL: PrintScreen 70, ScrollLock 71, Pause 72) | 0x7C, 0x7D, 0x7E | no son 0x2C/0x91/0x13 |
| F16–F19 (107–110) | 0x7F–0x82 | |
| teclado numérico 0–9, `*`, `+`, `-`, `.`, `/` | 0x60–0x69, 0x6A, 0x6B, 0x6D, 0x6E, 0x6F | |
| Enter del keypad (88) | 0x0D con bit de extendido (marca 0x8000 en la tabla) | Return (40) es 0x0D sin extendido |
| clear (NumLock, 83) | 0x90 | |
| `=` del keypad (103) | 0x13 (VK_PAUSE) | rareza de la tabla |
| Esc (41), Tab (43), Space (44) | 0x1B, 0x09, 0x20 | sin `WM_CHAR` de control |
| Caps (57) | 0x14 | |
| Shift izq/der (225/229) | 0xA0/0xA1, `wParam` 0x10 | |
| Control izq/der (224/228) | 0xA2/0xA3, `wParam` 0x11 | |
| Option izq/der (226/230) | 0xA4/0xA5, `wParam` 0x12 | no es tecla de sistema |
| Cmd izq/der (227/231) | 0x5B/0x5C (VK_LWIN/RWIN) | la tabla no lo manda a Ctrl |
| `\` ISO (50) y `<` ISO (100) | 0 (sin VK) | nosotros los mapeamos a 0xDC y 0xE2 |
| volumen, mute, medios | 0xAD 0xAE 0xAF 0xB0–0xB3 | macOS no los entrega a SDL |

Las letras y los signos se resuelven por el keycode que da la distribución activa (`SDL_GetKeyFromScancode`) y caen al scancode físico si no hay VK; nosotros usamos siempre la posición física (teclado estadounidense del invitado), que coincide en una disposición ANSI/ISO-US.

## No encontrado

- Ninguna conversión de Cmd a Ctrl en la capa de teclado. La consola de trucos es la fila `Control Shift C` de la tabla `F2` (ver abajo), con los mismos bytes en Aspyr y en la UC de EA; cómo llega ahí el Cmd+Shift+C documentado para Aspyr sigue sin localizarse.
- Filtrado de teclas reservadas: Cmd+Q, Cmd+H y Cmd+M los consume el menú de la aplicación de SDL antes de `SDL_KEYDOWN`; la capa no hace filtro propio.

## Atajos del juego (Windows → Mac)

Los atajos son datos: recursos de texto `KEYD` (tipo `0xA2E3D533`, grupo `0x8CA033A2`) dentro de `TSData/Res/UI/ui.package`. Leídos de la base y de SP9 de la UC de EA (2026-12-02). Aspyr: las diez tablas de la base son idénticas byte a byte a las de la UC, y F1 y F3 de las expansiones a las de SP9; F5 y F6 cambian con la expansión (SP9 es más nuevo que lo que trae Aspyr) y en F6 de Aspyr no se comparó el contenido.

- **Tablas** (instancia `0x6A9362F1`…`FA`): F1 trucos de la ventana principal (solo si el stub SecuROM `0x799a0d` lo permite, `0x55afc4`), F2 común a casi todos los modos, F3 barrio, F4 CAS, F5 lote, F6 herramientas de objeto, F7 camarógrafo, F8 viaje a comunidad, F9/FA cinemáticas. SP9 solo trae F1, F3, F5 y F6; las demás salen de la base (inferido: no se siguió el orden de carga).
- **Nombre → VK** (`0x7beefa`): `delete` = `0x2E` (`0x7bf2fb`; igual en Aspyr, `0x10197b335`), `back` = `0x08` (ninguna tabla lo usa), `` ` `` y `~` = `0xC0`, `[` `]` = `0xDB` `0xDD`, `-` `=` = `0xBD` `0xBB`, `,` `.` = `0xBC` `0xBE`, `NumPadN` = `0x60+N`; letras y números por su ASCII.
- **Código del atajo:** VK + Shift `0x10000` + Control `0x20000` + Alt `0x40000`, `up` = `0x10000000`. `all` registra también las combinaciones con modificadores.
- **Comparación** (`0x72135f`, clase de atajos `0x42E967BE`, vtable `0x120fc70`): busca exacto `VK | (máscara & 0xffffff8f) << 16`, más `0x10000000` si es al soltar; ignora los VK `0x10`–`0x12`. `Control Z` no responde a Ctrl+Shift+Z.
- **Modificadores:** salen del evento, no de `GetAsyncKeyState` ni de `cRZKeyboard`: cada `WM_KEYDOWN`/`WM_KEYUP` (`0x694b10`/`0x694b90`) lleva la máscara de `0x694770`, que pregunta por VK `0x10/0x11/0x12` → 1/2/4, botones → `0x10/0x20/0x40` y bit 30 de `lParam` → `0x40000000`. Que la función sea `GetKeyState` es inferencia: la primera instrucción salta a la VM de SecuROM; la vecina `0x6947e0` llama `GetKeyState` por la IAT `0x11d354c`. Vale para todas las filas de la tabla de abajo.
- **Enrutado** (`0x730230`, gestor de ventanas, vtable `0x12127b0`): actualiza `cRZKeyboard` (`+0x5c`), elige la ventana con foco `[WinMgr+0x34]` o, si no, `[+0x40]`, manda un aviso previo `0x1a` (gestor y ancestros), luego la tecla a la ventana y, si no la consumió, el aviso `0x1b` a sus ancestros. No se encontró en cuál de los dos avisos se consultan los atajos.
- **Campos de texto:** la ventana atiende la tecla en su vtable `+0x25c` (llamada por `0x6f033d`). De los 25 métodos distintos del exe solo `0x711bf3` (GZWinTextEdit) y `0x729567` tratan Backspace. En `0x711bf3`: `8` borra atrás, `0x2E` borra adelante, Ctrl+Z/Y deshacen y rehacen el texto, Ctrl+C/X/V copian, cortan y pegan.

| Acción (tabla) | Windows | Mac (nuestro puerto) |
|---|---|---|
| Vender / tirar el objeto levantado o seleccionado (F5, F6) | Supr (`0x2E`) | ⌫ o fn+⌫ |
| Borrar texto hacia atrás / hacia adelante (campo con foco) | Backspace / Supr | ⌫ / fn+⌫ |
| Deshacer / rehacer (F2; CAS F4) | Ctrl+Z / Ctrl+Y | ⌘Z / ⌘⇧Z o ⌘Y (Control también) |
| Cancelar (F2) | Esc | Esc |
| Girar objeto (F6) | `,` `.` | `,` `.` |
| Subir / bajar la elevación del objeto levantado (F6) | `[` `]` | las teclas en la posición de `[` `]` del teclado de EE. UU. |
| Pasar página del catálogo (F5) | `[` `]` | igual |
| Modos vivir/comprar/construir/álbum/opciones (F5) | F1–F5 | F1–F5 (fn+F si el sistema usa las teclas de medios) |
| Paneles del barrio (F3) | F1–F5 | F1–F5 |
| Negocio (F5) | Shift+F1, F6–F9 | ⇧F1, F6–F9 |
| Pausa (F5) | P, Pausa, `` ` ``, Num0 | P o `` ` `` (F15 llega como `VK_F15`, no como Pausa) |
| Velocidad 1/2/3 (F5) | 1 2 3, Num1–3 | 1 2 3 |
| Siguiente Sim (F5) | Espacio, N | Espacio, N |
| Centrar en el Sim activo (F5) | Enter | ↩ |
| Pisos (F5) | RePág / AvPág | fn+↑ / fn+↓ |
| Paredes (F5) | Inicio / Fin | fn+← / fn+→ |
| Herramientas (F5) | H mano, E cuentagotas, R diseño, F venta, J mazo, I al inventario, M siguiente ranura, U cursor de rayos X | mismas letras |
| Vista (F5) | T cenital, G techo, L día/noche, Tab o Y cambia cámara | mismas |
| Construir (F5) | Ctrl+F cuarto de casilla, Ctrl+E octagonal, Ctrl+D diagonal, `-` `=` tamaño del octágono | ⌘F, ⌘E, ⌘D, `-` `=` |
| Cámara (F2, F3, F5) | W A S D y flechas mover (Shift = rápido), Z X o Num+ Num− zoom, `=` `-` zoom continuo, `,` `.` girar | igual |
| Guardar / ir / saltar a cámara (F2) | Ctrl+4…9 / 4…9 / Shift+4…9 | ⌘4…9 / 4…9 / ⇧4…9 |
| Foto / video (F2, F3, F5) | C / V (B pausa el video) | C / V / B |
| Ocultar la interfaz (F2) | F10 | F10 (fn+F10) |
| Salir (F2) | Q, Alt+F4 | Q, ⌥F4 (⌘Q lo toma el menú de la app) |
| Consola de trucos (F2) | Ctrl+Shift+C | ⌘⇧C o ⌃⇧C |
| Depuración en tiempo real (F2) | Ctrl+Shift+S | ⌘⇧S |
| Trucos de la ventana principal (F1, solo si se cargan) | Ctrl+Shift+F/E/R/M/W/L/U, Ctrl+Alt+M, Ctrl+U/X/O, Shift+B/E/W, Alt+Enter | con ⌘ en lugar de Ctrl |

Por qué fallaban en Mac (2026-12-02):

- **⌫ no vendía:** la tabla pide `0x2E`; la tecla delete del Mac es Backspace (`0x08`) en nuestro perfil y en Aspyr (fila `0x2a` → VK `0x08` de la tabla en `0x20d1c80`, archivo). En Aspyr no se encontró remapeo (parser igual; búsqueda de `0x08` y `0x2E` juntos en su desensamblado, que no es exhaustiva) y sus textos en español e inglés dicen lo mismo ("Supr", "Delete"): hasta donde se pudo leer, allá vende solo fn+⌫.
- **⌘Z no deshacía:** en `/tmp/sims2_live.log` (2026-12-01 22:40) Cmd llegó como `VK_LWIN 0x5B` seguido de `0x5A`: ese build no tenía el perfil, así que el juego vio Z sola ("Zoom in"). La tecla sí llegó al invitado: no la consumió ningún menú. Con `cmd_as_ctrl` ⌘Z es `0x2005A` = `Control Z`. No hay log de ⌘Z con el perfil puesto.
- **⌘⇧Z no rehacía:** da `0x3005A`, que no está en ninguna tabla. El comando de rehacer (`0x55621a`) solo exige que el gestor de deshacer tenga algo que rehacer.
- **Menús propios:** nuestro único equivalente es ⌥⌘D (consola de desarrollo), que ninguna tabla usa. SDL 3.4.20 trae Ocultar, Salir, Cerrar, Minimizar, Pantalla completa; no hay menú Edición. Ninguna tabla usa Ctrl+W/H/M/Q solas. Ojo: "Cerrar" cierra la ventana del juego.

Qué se hizo:

- **⌫ según el foco** (`sims2::DeleteKeyFilter`, `src/delete_key.cpp`, sobre `X86HybridExecutor::SetHostInputFilter`): justo antes de que el invitado reciba el `WM_KEYDOWN`, en su propio hilo, lee la ventana con foco. Si es uno de los dos controles de texto queda Backspace; si es otra ventana pasa a Supr. La cadena es `[0x147861c]` (framework) → mapa de servicios en `+0x94` (`0x4062bc`) → servicio `0xA417445E` → WinMgr (se validan las vtables `0x121277c` y `0x12127b0`). Si algo no coincide (otro exe, arranque temprano) queda Backspace. El soltar siempre hace pareja con el pulsar.
- No se mandan `0x08` y `0x2E` juntos: con el cursor en medio de un nombre borrarían un carácter a cada lado.
- Decisión de diseño: con un solo delete, el significado depende del foco, como en las apps de Mac. No es el comportamiento de Aspyr. La KB no cubre la tecla delete; sí pide no pisar atajos del sistema (`ui/targets-focus-motion#focus-order-and-keyboard`), y ninguno se pisa.
- **⌘⇧Z** (`mac_chords`): llega como Ctrl+Y con Shift levantado para el invitado mientras dure la tecla.

**Sin probar en vivo.** Con `MACKY_TRACE_WND=1`: con un objeto levantado, ⌫ debe salir `msg=0x100 wp=0x2e`; en un campo de nombre, `wp=0x8`; ⌘Z, `wp=0x11` y `wp=0x5a`; ⌘⇧Z, `wp=0x59` tras `msg=0x101 wp=0x10`.

## Qué copiamos (`macky::win32kbd::KeyboardProfile::Sims2Mac()`)

- Solo `WM_KEYDOWN/UP`, nunca `WM_SYS*`; sin `WM_CHAR` de control; `WM_CHAR` solo del texto compuesto por el sistema (nosotros en cp1252, porque nuestra ventana es ANSI).
- F13–F15 en PrintScreen/ScrollLock/Pause.
- Decisión nuestra, no de Aspyr: Cmd actúa como Ctrl (un solo Ctrl para el invitado mientras haya Control o Cmd pulsado).
- Decisión nuestra, no de Aspyr (`mac_chords`): ⌘⇧Z llega como Ctrl+Y. Con Control real o Option no hay acorde.
- Decisión nuestra, no de Aspyr: ⌫ es Supr cuando el foco no está en un campo de texto (`sims2::DeleteKeyFilter`).
- El perfil por defecto sigue siendo el de un PC con Windows (para otros juegos).
