# Guiones de prueba de The Sims 2

Un guion es un archivo de texto que el juego ejecuta solo, paso a paso (esperar, clic, tecla, captura, salir), y que deja una línea `MACKY_GUION paso N ok|fallo` por paso en el log. Formato completo y plantilla para otros juegos: `../macky-core/docs/guion.md`.

```bash
cd /Users/eloboguerrero/GitHub/MackyGames/sims2-mac
../macky-core/tools/macky correr build/TheSims2.app --env MACKY_GUION=$PWD/guiones/abrir_barrio.txt --hasta "MACKY_GUION fin" --fallo "MACKY_GUION .* fallo" --max 300
```

- Las capturas quedan en `/tmp/macky_guion/` (cámbialo con `--env MACKY_GUION_SALIDA=<carpeta>`); nunca en el repo.
- `clic` coordinates are the game's for a 1604×1008 window (1552×1008 before `0195326`; the UI is centered, so a different width shifts x by half the difference). On another display the window size changes and they must be measured again.
- `salir` (y cualquier fallo) cierra el juego como SIGTERM: guarda HKCU, detiene el emulador y escribe la cobertura. No guarda la partida.
- Estados propios de Sims 2 para `esperar_estado`: `juego` (el emulador ya corre) y `dibujando` (primer cuadro con dibujo).

| Guion | Qué prueba |
|---|---|
| `abrir_barrio.txt` | Arranque → selector de barrios (captura) → abre Pleasantview → barrio con >1000 draws (captura) → salir |
