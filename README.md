# sonyzn2

Shared Capcom Sony ZN-2 board support over a pinned PSXRecomp submodule.
Game identity, discovery and packaging belong in separate consumer repositories.
The dependency shape follows the 32xllr/Genesis composition: board-specific
devices here, shared CPU/GTE/GPU/SPU mechanisms in `external/psxrecomp`.

The upstream board-provider preview is source-reviewed only. The measurements
below describe the previous fork; this pin has no new build or gameplay result.
REFERENCE execution and the software renderer remain selected. The UI's
system-files API must be on recomp-ui master before the selected board builds.

The current bring-up provides CAT702, the serial MCU model, ROM banking,
SIO0 wire transport, native EEPROM persistence and a target-local PSX board
profile with 4 MiB RAM and 2 MiB VRAM. The original COH-3002C BIOS and TGM game
run natively through startup into scripted single-player gameplay, with zero
interpreted instructions in the completed workload. Original Z80 and QSound
DSP firmware run in the integrated sound devices. Full mechanics, sound
fidelity and individual owner acceptance remain in progress. Native archive
setup through recomp-ui, current-build save/load, deterministic single-player
replay, guarded image mods and local rewind have built evidence. See the
individual results in [validation](docs/VALIDATION.md).

The [developer recompiler](docs/RECOMPILER.md) generates native C directly from
original ROM archives; game consumers supply their own manifests and recipes.

## Device tests

```sh
git submodule update --init
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure --timeout 0
```

No BIOS, game or security key dump is needed for the synthetic tests.

## Firmware qualification

The motherboard MCU firmware is undumped. Its deterministic serial protocol
model follows the pinned MAME reference; it does not execute original MCU
instructions. The qualification appears in the source, the compiled provider
identity and the build's `sonyzn2-board.json`. See [board audit](docs/BOARD_AUDIT.md)
and [third-party notices](THIRD_PARTY_NOTICES.md).

Original firmware/game images and generated retail code remain local inputs.
The original files are read-only inputs; valid mod plans can modify loaded
images and guest RAM with identity/expected-byte guards and rollback.

See [validation](docs/VALIDATION.md) for actual coverage and remaining work.
