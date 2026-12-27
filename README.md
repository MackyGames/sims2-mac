# The Sims 2 for Mac

Native port of *The Sims 2* (base game, expansion packs and stuff packs, Direct3D 9) for Macs with Apple Silicon, without Wine or Rosetta, built on [`macky-core`](https://github.com/MackyGames/macky-core). It runs with your own legal copy of the game.

## Status

In development: the neighborhood runs live on native Metal 4 with native ARM64 code, spatial audio, direct full screen and macOS Game Mode. Details in [AGENTS.md](AGENTS.md), plan in [PLAN.md](PLAN.md).

## What you need

- Your legal copy of *The Sims 2*.
- A Mac with Apple Silicon and macOS 26 or later.

## Build and run

Steps in [AGENTS.md](AGENTS.md#how-to-run-it).

## How it is built

Rules and findings in [AGENTS.md](AGENTS.md). CPU translation, Win32 and DirectX on Metal live in `macky-core`.

## License

The code in this repository is released under the [MIT license](LICENSE), © Lovozeto - Esteban Loboguerrero.

- *The Sims 2*, its files and its trademarks belong to their owners: the game is not included here (only the icon art listed below), and you need a legal copy to play.
- *The Sims 2* and its expansion and stuff packs are trademarks of Electronic Arts Inc. Game names, logos, icons and art are the property of Electronic Arts Inc. MackyGames is not affiliated with, endorsed or sponsored by Electronic Arts Inc.
- H&M and IKEA are trademarks of their respective owners.
- The pack icons in `resources/pack-icons/` are EA's art: redraws by CRIMINAL ELEMENTS (SteamGridDB) and spiker90910, and the original set compiled by Nopke.
- MackyGames is a trademark of Lovozeto - Esteban Loboguerrero. The MIT license covers the code, not the name or the mark.
