# Revisión de traducciones: sims2-mac (prefijo `sims2.`: pantalla de arranque y estado)

Todas las tablas (`<código>.strings`) las generó Claude el 2026-12-01, a partir del inglés (`en.strings`), con tono cercano y de tú. **Ninguna está revisada por una persona nativa.** 22 textos por idioma.

Cómo revisar: abre `<código>.strings`, lee cada línea y corrige directamente el texto (no toques las claves ni los `{0}`, `{1}`: son los datos que entran en la frase y se pueden mover de lugar). Corre `ctest -R locale` (o `sims2_language`) para confirmar que las claves y los marcadores siguen cuadrando. Cuando termines, cambia el estado y escribe tu nombre y la fecha.

Estados: `por revisar` · `revisado` · `revisado con cambios`.

| Código | Idioma | Estado | Revisó | Fecha | Notas |
|---|---|---|---|---|---|
| `en` | English | por revisar | | | Referencia: redactado por Claude, base de todas las tablas |
| `en-GB` | English (UK) | por revisar | | | Copia de en; revisar si algo suena raro en inglés británico |
| `es` | Español | por revisar | | | Neutro latinoamericano (tú, sin voseo ni giros de España) |
| `fr` | Français | por revisar | | | Tuteo (ton/ta) |
| `de` | Deutsch | por revisar | | | Du |
| `it` | Italiano | por revisar | | | Tu |
| `nl` | Nederlands | por revisar | | | Je/jij |
| `pt-BR` | Português (Brasil) | por revisar | | | Você |
| `pt-PT` | Português (Portugal) | por revisar | | | Tu, ortografía de Portugal |
| `pl` | Polski | por revisar | | | Forma neutra con «Ty» en mayúscula |
| `ru` | Русский | por revisar | | | Ты |
| `sv` | Svenska | por revisar | | | Du |
| `nb` | Norsk bokmål | por revisar | | | Du |
| `da` | Dansk | por revisar | | | Du |
| `fi` | Suomi | por revisar | | | Sinä |
| `cs` | Čeština | por revisar | | | Tykání |
| `hu` | Magyar | por revisar | | | Tegező |
| `ja` | 日本語 | por revisar | | | です・ます, tono cercano |
| `ko` | 한국어 | por revisar | | | 해요체 / 합쇼체 neutro |
| `zh-Hans` | 简体中文 | por revisar | | | 你 |
| `zh-Hant` | 繁體中文 | por revisar | | | 你, términos de Taiwán |
| `th` | ไทย | por revisar | | | ภาษาพูดสุภาพ |

Qué mirar con ojo: términos técnicos que se dejaron en inglés a propósito (shaders, pipelines, draws/frame, RSS, EIP, Metal, PE32, Win32, ARM64), la puntuación propia del idioma (espacio antes de `:` en francés, comillas «» en ruso, `：` en chino) y que ningún texto quede cortado en los diálogos (en `de`, `fi`, `hu` son los más largos).

## Claves nuevas: "Preparando el juego" (2026-12-01)

`sims2.boot.prepare_first_time` (hoy `macky.prepare.first_time` en macky-core) en los 22 idiomas, traducidas por Claude a partir del inglés, **todas por revisar**. Mirar: que "Command Line Tools" y la tecla **I** / Espacio se entiendan, y que el texto de espera no se corte en `de`, `fi`, `hu`.
