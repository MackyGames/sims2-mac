# The Sims 2 for Mac

Native port of *The Sims 2* (base game, expansion packs and stuff packs, Direct3D 9) for Apple Silicon Macs, without Wine or Rosetta, built on [`macky-core`](https://github.com/MackyGames/macky-core). It runs with the legal copy of the game that you own.

## Status

In development: the neighborhood runs live on native Metal 4 with native ARM64 code, spatial audio, direct full screen and macOS Game Mode. Details in [AGENTS.md](AGENTS.md) and the plan in [PLAN.md](PLAN.md).

## What you need

- Your legal copy of *The Sims 2*.
- A Mac with Apple Silicon and macOS 26 or later.

## Build and run

Steps in [AGENTS.md](AGENTS.md#how-to-run-it).

## How it is made

Rules and findings in [AGENTS.md](AGENTS.md). The CPU, Win32 and DirectX-over-Metal translation lives in `macky-core`.

## License

The code in this repository is published under the [MIT license](LICENSE), © Lovozeto - Esteban Loboguerrero.

- *The Sims 2*, its files and its trademarks belong to their owners: they are not included here and a legal copy is needed to play.
- MackyGames is a trademark of Lovozeto - Esteban Loboguerrero. The MIT license covers the code, not the name or the brand.
