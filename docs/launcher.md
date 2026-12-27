# The Sims 2 launcher

`TheSims2.app` opens `TheSims2Launcher` (SwiftUI). It installs the player's copy the first time and then starts `TheSims2`, which sits next to it in `Contents/MacOS`. What every game shares is in macky-core: [docs/launcher.md](../../macky-core/docs/launcher.md).

| File | What is there |
|---|---|
| `launcher/Skin.swift` | Colors, fonts and pictures. The pictures are the game's own, read from the copy at run time, except the pack icons below |
| `launcher/Model.swift` | What the launcher knows and does. Every flow is here |
| `launcher/Wizard.swift`, `launcher/Launcher.swift` | The screens |
| `tools/launcher_helper.mm` | `Contents/Helpers/sims2_launcher_helper`: finds, checks, copies, prepares and changes settings. Its commands are listed at the top of the file |
| `src/launcher_data.cpp` | Packs of a copy, which folder is a copy, sound setting |

## Pack icons

The copy only has 16 px pack icons, so the build puts sharper ones into `Contents/Resources/packs` (`cmake/bundle_pack_art.cmake`). They are EA's art: **they never enter git**, screenshots included.

- Folder: `~/Library/Application Support/MackyGames/build-art/sims2/pack-icons` (change it with `-DSIMS2_PACK_ART_DIR=<folder>`), one `<pack id>.png` per pack (`EP1.png` … `EP9.png`, `SP1.png` … `SP8.png`).
- Order: bundled icon, then the copy's own, then the green diamond.
- Without the folder (CI, another Mac) the build succeeds without them. Releases are built on a Mac that has it.
- The legal notice is in Settings > Legal notice.

## Which copies

| Copy | In the launcher | Starts today |
|---|---|---|
| Steam (Legacy Collection) | Found by itself in every Steam library. **Played from Steam's folder: never copied, never deleted** (`in_place` in the helper's answer); uninstalling is asked to Steam | Not tried to the end: needs the player's Steam session |
| EA App (Ultimate Collection) | Found in bottles, or brought as a `.zip` or folder | No: EA's activation is not supported yet |
| Installed on a PC from the discs | `.zip` or folder | No: SecuROM |
| Discs or ISO, Mac App Store (Super Collection) | Shown disabled, "coming soon" | No |

The development exe is recognized and refused (`NotForPlayers`): it is not a source for players.

## What it writes

- `~/Library/Application Support/MackyGames/TheSims2/launcher.cfg`: where the game is (our copy, or Steam's folder), whether the setup ended, surround and the failure log.
- `idioma.cfg`, `pantalla_completa.cfg`, `cache_compartida.cfg`: the same files the game uses.
- `SoundOutputMode` in the game's `userProps.xml`: `5.1` unless the player turned surround off. Before the first game the file does not exist, so the launcher creates it with that and `propertyRevision` 6: the game discards a file without its revision, and takes everything else from `globalProps.xml`.
- `~/Library/Logs/MackyGames/The Sims 2.log`, when the failure log is on.

## Checking it

- `TheSims2Launcher --shots <dir>` writes one picture per screen with what this Mac has.
- Run it with an isolated home so it never touches real settings or saves: `HOME=<dir> CFFIXED_USER_HOME=<dir>`.
- `ctest -R 'launcher|language'`.
