# Building from source

This is for developers. If you only want to play, download the `.dmg` from [Releases](https://github.com/MackyGames/sims2-mac/releases) (see the [README](../README.md#getting-started)).

## Prerequisites

- A Mac with Apple Silicon and macOS 26 or later.
- Apple's Command Line Tools: `xcode-select --install`
- [Homebrew](https://brew.sh), and with it: `brew install cmake ninja sdl2 pkg-config`
- Your own legal copy of *The Sims 2*.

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

The app opens a launcher that looks for your copy and guides you. See the [README](../README.md#status) for which copies work today.

## More

- [AGENTS.md](../AGENTS.md#how-to-run-it): options for development, signing, tests and diagnostics.
- [docs/launcher.md](launcher.md): how the launcher works.
- [CONTRIBUTING.md](../CONTRIBUTING.md): how to help.
