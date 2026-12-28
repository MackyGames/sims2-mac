# The Sims 2 launcher

`TheSims2.app` opens `TheSims2Launcher` (SwiftUI). It installs the player's copy the first time and then starts `TheSims2`, which sits next to it in `Contents/MacOS`. What every game shares is in macky-core: [docs/launcher.md](../../macky-core/docs/launcher.md).

| File | What is there |
|---|---|
| `launcher/Skin.swift` | Colors, fonts and pictures. The pictures are the game's own, read from the copy at run time, except the pack icons below |
| `launcher/Main.swift` | What this game declares: sources of the copy, packs, mods, settings. The screens, the first run and the shared texts are macky-core's |
| `tools/launcher_helper.mm` | `Contents/Helpers/sims2_launcher_helper`: finds, checks, copies, prepares and changes settings. `steps` and `prepare` are the list of steps of [macky-core](../../macky-core/docs/launcher.md#the-list-of-steps) (copy, tools, translate), so MackyStore prepares the game the same way. Its commands are listed at the top of the file |
| `src/launcher_data.cpp` | Packs of a copy, which folder is a copy, sound setting |

## Pack icons

The copy only has 16 px pack icons, so the build puts sharper ones into `Contents/Resources/packs` (`cmake/bundle_pack_art.cmake`).

- Files: `resources/pack-icons/<pack id>.png` (`EP1.png` … `EP9.png`, `SP1.png` … `SP8.png`); another folder with `-DSIMS2_PACK_ART_DIR=<folder>`. A build tree configured before they were in git keeps its old folder until that option is set again.
- They are EA's art and fan redraws of it, in git by Esteban's decision (2026-12-27); authors in [CREDITS.md](../CREDITS.md). The other pictures of the game still never enter git.
- Order: bundled icon, then the copy's own, then the green diamond.
- The legal notice is in Settings > Legal notice.

## Which copies

| Copy | In the launcher | Starts today |
|---|---|---|
| Steam (Legacy Collection) | Found by itself in every Steam library. **Played from Steam's folder: never copied, never deleted** (`in_place` in the helper's answer); uninstalling is asked to Steam | No: Steam's protection refuses it (`S:0000065432`, macky-core `docs/sintomas.md`); the loading screen says so |
| EA App (Ultimate Collection) | Found in bottles, or brought as a `.zip` or folder | No: EA's activation is not supported yet |
| Installed on a PC from the discs | `.zip` or folder | No: SecuROM |
| Discs or ISO, Mac App Store (Super Collection) | Shown disabled, "coming soon" | No |

The development exe is recognized and refused (`NotForPlayers`): it is not a source for players.

With an EA App copy the game stops at `Activation.dll` and says that we cannot activate it yet. It never reaches EA's servers, so the message does not blame them.

## Sharing the build cache

Asked once, at the end of the first run (`WizardStep.share`), on a screen that explains how it works. The game itself never asks. It can be changed in Settings.

## What it writes

- The game itself, when it has to be copied: `<disk>/Library/Application Support/MackyGames/The Sims 2/Game` (`GamePlace` in macky-core), or a folder the player picks.
- `~/Library/Application Support/MackyGames/TheSims2/launcher.cfg`: where the game is (our copy, or Steam's folder), whether the setup ended, surround and the failure log.
- `idioma.cfg`, `pantalla_completa.cfg`, `cache_compartida.cfg`: the same files the game uses.
- `SoundOutputMode` in the game's `userProps.xml`: `5.1` unless the player turned surround off. Before the first game the file does not exist, so the launcher creates it with that and `propertyRevision` 6: the game discards a file without its revision, and takes everything else from `globalProps.xml`.
- `~/Library/Logs/MackyGames/The Sims 2.log`, when the failure log is on.

## Checking it

- `SIMS2_DEV_RUN=1` in the launcher's environment: Play starts what `launch.cfg` names (`exe=`, `native_module=`) over the copy the game finds by itself. For development; nothing in the launcher shows it.
- `TheSims2Launcher --opens` ends with 0 if the launcher can open. The update asks the new version this.
- `TheSims2Launcher --shots <dir>` writes one picture per screen with what this Mac has.
- Run it with an isolated home so it never touches real settings or saves: `HOME=<dir> CFFIXED_USER_HOME=<dir>`.
- `ctest -R 'launcher|language'`.
