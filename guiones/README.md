# The Sims 2 test scripts

A script (*guion*) is a text file that the game runs by itself, step by step (wait, click, key, capture, quit), and that leaves one `MACKY_GUION paso N ok|fallo` line per step in the log. Full format and a template for other games: `../macky-core/docs/guion.md`.

```bash
cd /Users/eloboguerrero/GitHub/MackyGames/sims2-mac
../macky-core/tools/macky correr build/TheSims2.app --env MACKY_GUION=$PWD/guiones/abrir_barrio.txt --hasta "MACKY_GUION fin" --fallo "MACKY_GUION .* fallo" --max 300
```

- Captures go to `/tmp/macky_guion/` (change it with `--env MACKY_GUION_SALIDA=<folder>`); never into the repo.
- `clic` coordinates are the game's for a 1604×1008 window (1552×1008 before `0195326`; the UI is centered, so a different width shifts x by half the difference). On another display the window size changes and they must be measured again.
- `salir` (and any failure) closes the game as SIGTERM: it saves HKCU, stops the emulator and writes the coverage. It does not save the game.
- Sims 2's own states for `esperar_estado`: `juego` (the emulator is already running) and `dibujando` (first frame with drawing).

| Script | What it tests |
|---|---|
| `abrir_barrio.txt` | Launch → neighborhood selector (capture) → opens Pleasantview → neighborhood with >1000 draws (capture) → quit |
| `saltar_video.txt` | Same as `abrir_barrio.txt` plus one click 1 s after the first frame (skips the EA logo video); the selector capture must not show a neighborhood |
| `teclear.txt` | One language (`MACKY_LANG`): skips the video, opens Pleasantview → Families → Create New Family, types Cyrillic, Japanese, Korean, Chinese and Thai into the family name field (capture). Checks `WM_CHAR` in the guest's ANSI code page end to end |
