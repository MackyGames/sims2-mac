# sims2-mac — Architecture Plan

Native port of *The Sims 2* (base game, all expansion packs and stuff packs) for Apple Silicon on Metal.

---

## 🎯 Goal
Definitively overcome the limitations of Aspyr's old Mac version (which never received key expansions such as *FreeTime* or *Apartment Life*, and suffers from graphics glitches on Apple Silicon) by running the full PC binaries on Metal.

---

## 💎 Specific Challenges and Solutions
1. **GPU detection and Graphics Rules:**
   * On PC, *The Sims 2* reads `Graphics Rules.sgr` and `Video Cards.sgr` to configure the visual options according to the graphics card vendor.
   * `macky-core` will report to the game a high-end Direct3D 9 compatible card profile, enabling soft shadows, water reflections and maximum resolution without the classic black square shadows bug.
2. **Cumulative expansion structure:**
   * In *The Sims 2*, every expansion runs on the executable of the latest installed expansion (`Sims2EP9.exe` for Mansion & Garden Stuff). The pipeline focuses on that master executable while it reads the `.package` assets from all the previous folders.
3. **The Sims Life Stories:**
   * It is a standalone executable optimized for laptops and lives in its own repo, [`simslifestories-mac`](../simslifestories-mac/). Whatever it needs from `macky-core` it reuses from there; no code is copied between repos.

---

## 💻 Tech Stack
* **Language:** C++17 on `macky-core`.
* **Base engine:** `macky-core` (Direct3D 9 on Metal).
* **Data input:** Original discs or install files of The Sims 2: Ultimate Collection.

---

## 🚀 Implementation Plan (MVP in 4 Steps)

* **Step 1 (Linking the master executable):**
  * Configure `macky-core` to intercept `Sims2EP9.exe` (or the base `Sims2.exe`).
  * Redirect neighborhood saves and downloads to `~/Documents/Games/The Sims 2/` (marked "Keep Downloaded" in iCloud).
* **Step 2 (Simulation and lighting shaders):**
  * Map the skin, clothing and day/night cycle shaders to Metal.
* **Step 3 (Expansions and audio/video):**
  * Verify sequential loading of `.package` files and redirection of audio (`dsound.dll` + `winmm.dll`) and video (`avifil32.dll`, `msvfw32.dll`, `vp6vfw.dll`).
* **Step 4 (Standalone `.app` packaging):**
  * Generate `TheSims2.app` with fullscreen and Retina support for MacBook Pro displays.
* **Step 5 (Companion tools):**
  * Support running **The Sims 2 Body Shop** (`TS2BodyShop.exe`, included in physical copies / EA's *Ultimate Collection*; absent from the Steam *Legacy Collection*) on `macky-core`.
  * Reimplement a native `.Sims2Pack` installer into `~/Documents/Games/The Sims 2/Downloads/` faithfully copying the UI design of `PackageInstaller.exe`.
