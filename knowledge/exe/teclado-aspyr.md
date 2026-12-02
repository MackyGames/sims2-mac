---
summary: How the Aspyr Mac release of The Sims 2 (1.2.5, x86_64, SDL 2.0.5) turns macOS keys into the engine's Windows-style key messages, and what our host keyboard copies
tier: investigating
last_verified: 2026-12-02
review_by: 2027-03-02
sources:
  - publisher: Aspyr, The Sims 2 for Mac (com.aspyr.sims2.appstore 1.2.5), Contents/MacOS/Sims2XP_Exe, read statically (otool/objdump), never run
    url: file:///Applications/The%20Sims%202.app/Contents/MacOS/Sims2XP_Exe
  - publisher: Sims2EP9.exe (rld-s2mg build) decompiled with Ghidra
    url: file:///Users/eloboguerrero/Downloads/rld-s2mg/Sims2EP9.exe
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

- Ninguna conversión de Cmd a Ctrl en la capa de teclado. El atajo documentado de la consola de trucos en Mac (Cmd+Shift+C) tiene que resolverse dentro del motor; no se pudo localizar estáticamente.
- Filtrado de teclas reservadas: Cmd+Q, Cmd+H y Cmd+M los consume el menú de la aplicación de SDL antes de `SDL_KEYDOWN`; la capa no hace filtro propio.

## Qué copiamos (`macky::win32kbd::KeyboardProfile::Sims2Mac()`)

- Solo `WM_KEYDOWN/UP`, nunca `WM_SYS*`; sin `WM_CHAR` de control; `WM_CHAR` solo del texto compuesto por el sistema (nosotros en cp1252, porque nuestra ventana es ANSI).
- F13–F15 en PrintScreen/ScrollLock/Pause.
- Decisión nuestra, no de Aspyr: Cmd actúa como Ctrl (un solo Ctrl para el invitado mientras haya Control o Cmd pulsado).
- El perfil por defecto sigue siendo el de un PC con Windows (para otros juegos).
