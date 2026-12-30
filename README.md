# The Sims 2 for Mac

A project to play the Windows version of *The Sims 2*, with its expansion and stuff packs, on Macs with Apple Silicon, without Wine or Rosetta.

> **Now in beta pre-release** (v0.1.0-beta.1, built with `macky-core` 0.1.1). Signed test builds for macOS. This is an independent open source project, not affiliated with Electronic Arts, Maxis, Microsoft, Valve or Apple. You need your own legal copy of the game; nothing from the game is included. [Details](#not-affiliated-with-anyone).

![The native macOS setup wizard where you select your copy of The Sims 2 (shown in Spanish)](docs/screenshots/launcher-copy-selection.png)

*The native macOS setup wizard for selecting your copy of The Sims 2 (shown in Spanish).*

## What Macky is and where it comes from

**Macky** (MackyGames) is an open source project to play classic PC games on Macs with Apple Silicon, without Wine or Rosetta. The shared part is [`macky-core`](https://github.com/MackyGames/macky-core); each game has its own repository on top of it.

MackyGames is made by Lovozeto (Esteban Loboguerrero), who wanted to play these games on a Mac. We are not engineers. We build it with the help of two AI tools, Claude and Antigravity, and we check the results by running the tests and the games. If you know more than we do about any of this, [we would love your help](CONTRIBUTING.md).

## Which game this is for, and who owns it

| | |
|---|---|
| Game | *The Sims 2* (2004), PC version, with its expansion and stuff packs |
| Developer | Maxis |
| Publisher and rights holder | Electronic Arts Inc. |

This repository has the code that runs the game on a Mac, not the game. The only art from the game in it is the set of pack icons, the logo and the launcher screenshots (see [CREDITS.md](CREDITS.md) and [License](#license)).

## Status

Beta pre-release: it works on the machine we tested, but expect rough edges.

**Tested on:** a MacBook Pro with Apple M4 Pro (24 GB RAM), macOS 27.4, with the Steam copy (Legacy Collection): neighborhood, family, entering a lot, Create a Sim, sound and native full screen.

**Not tested yet:**

- Other Apple Silicon Macs.
- macOS 26, the minimum we target.
- Saving and loading reliability, and long play sessions. Back up `Documents/Games/The Sims 2` before you play, and do not use it with a neighborhood you cannot lose.

**Which copies work today:**

| Your copy | Today |
|---|---|
| Steam (Legacy Collection) | Works in this pre-release. It needs Steam open **and** the Windows `steamclient.dll` (for example from Steam for Windows in CrossOver). We cannot redistribute that file. |
| EA App (Ultimate Collection) | The launcher detects it, but EA's activation is not supported yet |
| PC discs, ISO, or installed from discs | Not supported yet (disc protection) |
| Mac App Store (Super Collection) | Not supported yet |

## What you need

- A Mac with Apple Silicon and macOS 26.0 or later.
- Your own legal copy of *The Sims 2* (see the table above).

## Getting started

1. Download the `.dmg` from [Releases](https://github.com/MackyGames/sims2-mac/releases) and drag **The Sims 2** to Applications.
2. Open it normally. The launcher looks for your copy and guides you.

Want to build it yourself? See [docs/building.md](docs/building.md).

## We are looking for help

You do not need to be an expert: players, testers on other Macs, programmers and translators are all welcome. How to start is in [CONTRIBUTING.md](CONTRIBUTING.md).

## Learn more

- [docs/building.md](docs/building.md): build and run from source.
- [CONTRIBUTING.md](CONTRIBUTING.md): how to help.
- [AGENTS.md](AGENTS.md): rules, findings and how to run it for development.
- [PLAN.md](PLAN.md): the plan. [docs/launcher.md](docs/launcher.md): how the launcher works.

## Acknowledgments

Thank you to the open-source projects we study as technical references — especially [DXVK](https://github.com/doitsujin/dxvk), [DXMT](https://github.com/3Shain/dxmt), [Wine](https://gitlab.winehq.org/wine/wine), [x86recomp](https://github.com/JTM-rootstorm/x86recomp), [daisy](https://github.com/nullmoth/daisy), and NX2Apple — as well as the community artists credited in [CREDITS.md](CREDITS.md). We never copy code from reference projects; we study their mechanisms and reimplement what we need in [`macky-core`](https://github.com/MackyGames/macky-core#acknowledgments), where the full list of reference projects lives.

## Not affiliated with anyone

This is an independent, open source project. It is **not affiliated with, endorsed by or sponsored by** any of the companies named here.

- *The Sims 2* and its expansion and stuff packs are trademarks of Electronic Arts Inc. Game names, logos, icons and art are the property of Electronic Arts Inc.
- H&M and IKEA are trademarks of their respective owners.
- Windows, DirectX, Direct3D and Xbox are trademarks of Microsoft. Steam is a trademark of Valve Corporation. Apple, Mac, macOS and Metal are trademarks of Apple Inc.
- Any other name belongs to its owner. We use names only to say what the project works with.

## License

The code in this repository is released under the [MIT license](LICENSE), © Lovozeto - Esteban Loboguerrero. The license covers our code only.

- The game is not included, and you need a legal copy to play.
- The game logos and art visible in the screenshots belong to Electronic Arts Inc. and are outside the MIT license.
- The pack icons in `resources/pack-icons/` are EA's art and are not under the MIT license: redraws by CRIMINAL ELEMENTS (SteamGridDB) and spiker90910, and the original set compiled by Nopke. The app icon is based on one by littledica. Links in [CREDITS.md](CREDITS.md).
- Games, their files and their trademarks belong to their owners.
- MackyGames is a trademark of Lovozeto - Esteban Loboguerrero. The MIT license does not cover the name or the mark.
