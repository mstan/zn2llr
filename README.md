# Sony ZN-2 Recompiler

An early Sony ZN-2 recompilation framework built upon
[psxrecomp](https://github.com/RetroPortingToolKit/psxrecomp).

This ecosystem was built as a **proof of concept** and currently supports one
title: [Tetris The Grand Master](https://github.com/mstan/TGMRecomp).
It is very early, and its maturity ultimately relies on psxrecomp together with
the completeness of the ZN-2-specific board integration.

## TGM in action

These screenshots show the TGM consumer running on the ZN-2 stack.

![TGM gameplay](docs/screenshots/tgm-gameplay-01.png)

![TGM gameplay](docs/screenshots/tgm-gameplay-02.png)

![TGM gameplay](docs/screenshots/tgm-gameplay-03.png)

For the Windows player and its required inputs, see
[TGMRecomp](https://github.com/mstan/TGMRecomp).

## For developers

The ZN-2 layer provides board integration, recompilation profiles and developer
tooling. The underlying MIPS recompiler and shared runtime infrastructure come
from [psxrecomp](https://github.com/RetroPortingToolKit/psxrecomp).

Clone this repository with its submodules:

```sh
git clone --recurse-submodules https://github.com/mstan/sonyzn2.git
```

[TGMRecomp](https://github.com/mstan/TGMRecomp) is the current reference consumer.
Use the committed generation tools with original board and game inputs, build an
optimized player, and package it through the [shared player packager](tools/package_player.py).
Generation and compilation belong to this developer workflow; players use the
compiled title release.

Keep shared ZN-2 board support and tooling here, game data and consumer hooks in
the title repository, and reusable PSX mechanisms upstream in psxrecomp.

## License and credits

See [LICENSE](LICENSE) and [third-party notices](THIRD_PARTY_NOTICES.md) for licensing and credits.
