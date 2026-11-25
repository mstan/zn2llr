# Validation

## Serial provider candidate

Validated 2026-11-25 with MinGW GCC 15.2.0 on Windows, Release/O2.

| Case | Result |
| --- | --- |
| CAT702 deselection, reset, fixed transform stream and synthetic key response | Pass |
| CAT702 repeated-edge refusal and mid-transfer deterministic continuation | Pass |
| MCU 50 us ready delay, 5 us DSR pulse and cancellation | Pass |
| MCU digital packet, analog priority/packet and latched input | Pass |
| MCU trackball signed/wrapped deltas and history update | Pass |
| MCU backwards-time rejection and mid-byte state continuation | Pass |
| CMake device target, registered test, generated MCU build disclosure | Pass |
| Actual BIOS/game observation of either provider | Not run |
| Native BIOS reset through handoff and playable TGM | Not implemented |
| LLE sound, recomp-ui consumer, persistence and owner playtest | Not implemented |
| Shared PS1 runtime changes/regression qualification | Pending baseline |

The fixture uses synthetic keys and inputs only. It tests the modeled protocol;
it is not independent original-hardware qualification. Reference sources and
limitations are listed in [BOARD_AUDIT.md](BOARD_AUDIT.md).

Reproduce with the device test commands in [README](../README.md). The same
fixture also passed a direct C11/O2 build with `-Wall -Wextra -Werror`.
