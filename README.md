# The Sims 2 for Mac

A project to play the Windows version of *The Sims 2*, with its expansion and stuff packs, on Macs with Apple Silicon, without Wine or Rosetta.

> **Not ready for players yet.** This is not an official product: we are not affiliated with Electronic Arts, Microsoft, Valve or Apple. The game is not included. [Details](#not-affiliated-with-anyone).

## What Macky is and where it comes from

**Macky** (MackyGames) is an open source project to play classic PC games on Macs with Apple Silicon, without Wine or Rosetta. The shared part is [`macky-core`](https://github.com/MackyGames/macky-core); each game has its own repository on top of it.

MackyGames is made by Lovozeto (Esteban Loboguerrero), who wanted to play these games on a Mac. We are not engineers. We build it with the help of two AI tools, Claude and Antigravity, and we check the results by running the tests and the games. If you know more than we do about any of this, [we would love your help](#we-are-looking-for-help).

## Which game this is for, and who owns it

| | |
|---|---|
| Game | *The Sims 2* (2004), PC version, with its expansion and stuff packs |
| Developer | Maxis |
| Publisher and rights holder | Electronic Arts Inc. |

This repository has the code that runs the game on a Mac, not the game. The only art from the game in it is the set of pack icons, listed in [CREDITS.md](CREDITS.md).

## Status

In development. In our development setup the game reaches the neighborhood, enters a lot and opens Create a Sim, with sound and full screen.

**None of the copies a player can have starts yet:**

| Your copy | Today |
|---|---|
| Steam (Legacy Collection) | The launcher finds it, but its protection stops it |
| EA App (Ultimate Collection) | The launcher finds it, but EA's activation is not supported yet |
| Installed from the discs on a PC | Stopped by the disc protection |
| Discs, ISO or Mac App Store | Not supported yet |

Other known problems: the 3D area of Create a Family can draw black, and Live mode can be slow. Saving and loading still have to be checked. Do not use it with a neighborhood you care about.

## What you need

- A Mac with Apple Silicon and macOS 26 or later.
- Your own legal copy of *The Sims 2*.
- Apple's Command Line Tools: `xcode-select --install`
- [Homebrew](https://brew.sh), and with it: `brew install cmake ninja sdl2 pkg-config`

## Build and run

`macky-core` and `sims2-mac` must be side by side in the same folder.

```bash
git clone https://github.com/MackyGames/macky-core.git
git clone https://github.com/MackyGames/sims2-mac.git
cd sims2-mac
cmake -B build
cmake --build build
open build/TheSims2.app
```

The app opens a launcher that looks for your copy and guides you. For now it stops where the table above says. Options for development are in [AGENTS.md](AGENTS.md#how-to-run-it).

## We are looking for help

You do not need to be an expert. This is what helps most:

- **Players who know the game well:** tell us how it behaves on Windows, so we can compare. Videos and screenshots help.
- **People with a Mac:** build it, open the launcher with your copy and tell us where it stops.
- **Programmers:** Direct3D 9, Metal, Windows functions and x86 translation. Most of that work happens in `macky-core`.
- **Translators:** the launcher's texts need native speakers.

**How to start**

1. Look through the [open issues](https://github.com/MackyGames/sims2-mac/issues), or open a new one and tell us what you found or what you want to try.
2. For a change, make a branch named `type/short-description` (for example `fix/window-focus`), keep it to one thing and open a pull request. Say what you tested and on which Mac.
3. Write issues, code and pull requests in English. It does not have to be perfect.

**Never send** game files, cracks, serial numbers, modules translated from a game, or logs with personal data.

## Learn more

- [AGENTS.md](AGENTS.md): rules, findings and how to run it for development.
- [PLAN.md](PLAN.md): the plan. [docs/launcher.md](docs/launcher.md): how the launcher works.

## Not affiliated with anyone

This is an independent, open source project. It is **not affiliated with, endorsed by or sponsored by** any of the companies named here.

- *The Sims 2* and its expansion and stuff packs are trademarks of Electronic Arts Inc. Game names, logos, icons and art are the property of Electronic Arts Inc.
- H&M and IKEA are trademarks of their respective owners.
- Windows, DirectX, Direct3D and Xbox are trademarks of Microsoft. Steam is a trademark of Valve Corporation. Apple, Mac, macOS and Metal are trademarks of Apple Inc.
- Any other name belongs to its owner. We use names only to say what the project works with.

## License

The code in this repository is released under the [MIT license](LICENSE), © Lovozeto - Esteban Loboguerrero. The license covers our code only.

- The game is not included, and you need a legal copy to play.
- The pack icons in `resources/pack-icons/` are EA's art and are not under the MIT license: redraws by CRIMINAL ELEMENTS (SteamGridDB) and spiker90910, and the original set compiled by Nopke. The app icon is based on one by littledica. Links in [CREDITS.md](CREDITS.md).
- Games, their files and their trademarks belong to their owners.
- MackyGames is a trademark of Lovozeto - Esteban Loboguerrero. The MIT license does not cover the name or the mark.
