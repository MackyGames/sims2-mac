# The Sims 2 test scripts

A script (*guion*) is a text file that the game runs by itself, step by step (wait, click, key, capture, quit), and that leaves one `MACKY_GUION paso N ok|fallo` line per step in the log. Full format and a template for other games: `../macky-core/docs/guion.md`.

```bash
cd /Users/eloboguerrero/GitHub/MackyGames/sims2-mac
../macky-core/tools/macky correr build/TheSims2.app --env MACKY_GUION=$PWD/guiones/abrir_barrio.txt --hasta "MACKY_GUION fin" --fallo "MACKY_GUION .* fallo" --max 300
```

- Captures go to `/tmp/macky_guion/` (change it with `--env MACKY_GUION_SALIDA=<folder>`); never into the repo.
- `clic` coordinates are the game's for the 1552×1008 window. On another display the window size changes and they have to be measured again.
- `salir` (and any failure) closes the game as SIGTERM: it saves HKCU, stops the emulator and writes the coverage. It does not save the game.
- Sims 2's own states for `esperar_estado`: `juego` (the emulator is already running) and `dibujando` (first frame with drawing).

| Script | What it tests |
|---|---|
| `abrir_barrio.txt` | Launch → neighborhood selector (capture) → opens Pleasantview → neighborhood with >1000 draws (capture) → quit |
| `idioma.txt` | One language picked with `MACKY_LANG` (and `MACKY_GUION_SALIDA=/tmp/macky_guion/idioma/<code>`): loading (capture) → picker (capture) → a neighborhood card (capture) → neighborhood (capture) → quit. Checks that the game's text draws in that language |
