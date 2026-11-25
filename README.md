# sonyzn2

Shared Capcom Sony ZN-2 board support over a pinned PSXRecomp submodule.
Game identity, discovery and packaging belong in separate consumer repositories.
The dependency shape follows the 32xllr/Genesis composition: board-specific
devices here, shared CPU/GTE/GPU/SPU mechanisms in `external/psxrecomp`.

The current bring-up provides CAT702 and serial MCU devices. Native BIOS/game
boot, graphics geometry, sound and the recomp-ui game consumer are still being
implemented; a passing device test is not a playable-game claim.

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
