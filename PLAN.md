# sims2-mac — Plan de Arquitectura

Port nativo de *The Sims 2* (juego base, todas las expansiones y packs de accesorios) para Apple Silicon sobre Metal.

---

## 🎯 Objetivo
Superar definitivamente las limitaciones de la antigua versión de Aspyr para Mac (que nunca recibió expansiones clave como *Y sus Hobbies* o *Comparten Piso*, y sufre de fallos gráficos en Apple Silicon) ejecutando los binarios completos de PC sobre Metal.

---

## 💎 Desafíos Específicos y Soluciones
1. **Detección de GPU y Graphic Rules:**
   * En PC, *The Sims 2* lee `Graphics Rules.sgr` y `Video Cards.sgr` para configurar las opciones visuales según el fabricante de la tarjeta gráfica.
   * `macky-core` reportará al juego un perfil de tarjeta compatible con Direct3D 9 de alta gama, habilitando sombras suaves, reflejos de agua y resolución máxima sin el clásico bug de sombras negras cuadradas.
2. **Estructura de Expansiones Acumulativa:**
   * En *The Sims 2*, cada expansión corre sobre el ejecutable de la última expansión instalada (`Sims2EP9.exe` para Mansiones y Jardines). El pipeline se enfoca en ese ejecutable maestro mientras lee los activos `.package` de todas las carpetas anteriores.
3. **The Sims: Historias de la Vida (Life Stories):**
   * Es un ejecutable independiente optimizado para portátiles y vive en su propio repo, [`simslifestories-mac`](../simslifestories-mac/). Lo que necesite de `macky-core` lo reusa desde ahí; no se copia código entre repos.

---

## 💻 Stack Tecnológico
* **Lenguaje:** C++17 sobre `macky-core`.
* **Motor Base:** `macky-core` (Direct3D 9 sobre Metal).
* **Entrada de Datos:** Discos originales o archivos de instalación de The Sims 2: Ultimate Collection.

---

## 🚀 Plan de Implementación (MVP en 4 Pasos)

* **Paso 1 (Enlace del Ejecutable Maestro):**
  * Configurar `macky-core` para interceptar `Sims2EP9.exe` (o `Sims2.exe` base).
  * Redirigir el guardado de barrios y descargas a `~/Documents/Games/The Sims 2/` (marcada como "Keep Downloaded" en iCloud).
* **Paso 2 (Shaders de Simulación e Iluminación):**
  * Mapear los shaders de piel, ropa y ciclos de día/noche a Metal.
* **Paso 3 (Expansiones y Audio/Video):**
  * Verificar carga secuencial de archivos `.package` y redirección de audio (`dsound.dll` + `winmm.dll`) y video (`avifil32.dll`, `msvfw32.dll`, `vp6vfw.dll`).
* **Paso 4 (Empaquetado `.app` Autónomo):**
  * Generar `TheSims2.app` con soporte de pantalla completa y Retina para pantallas de MacBook Pro.
* **Paso 5 (Herramientas complementarias):**
  * Soportar ejecución de **The Sims 2 Body Shop** (`TS2BodyShop.exe`, incluido en copias físicas / *Ultimate Collection* de EA; ausente en Steam *Legacy Collection*) sobre `macky-core`.
  * Reimplementar un instalador nativo de `.Sims2Pack` hacia `~/Documents/Games/The Sims 2/Downloads/` copiando fielmente el diseño de UI de `PackageInstaller.exe`.
