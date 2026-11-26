# Validation

## Board bring-up candidate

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
| Fixed/banked ROM windows, widths, bank selection and loaded-image bounds | Pass, synthetic |
| Archive member identity and deterministic region assembly | Pass, synthetic |
| PS1/ZN-2 RAM and software VRAM geometry, transfer/wrap and rational sample clock | Pass, component checks |
| External board bus ownership, map validation and access widths | Pass, synthetic |
| SIO0 FIFO widths, pin order, baud scheduling and IRQ behavior | Pass, synthetic |
| Two-player button wiring, coin/start, service/test and input isolation | Pass, pure wiring fixture; built gameplay proof pending |
| AT28C16 byte-write timing, busy DQ7 polling, reset and state continuation | Pass, synthetic component check |
| Native EEPROM file round trip, malformed-file rejection and atomic replacement | Pass, isolated file check; guest initialization writes produce a complete native file |
| Native module CRC guards over banked ROM, mixed spans, patches and rollback | Pass, synthetic; device reads are not used for code identity |
| PS1/ZN-2 progressive field and interlace GPU status observations | Pass, production reader fixture; PS1 observation preserved |
| Original QSound DSP firmware initialization, stereo serial output and command storage | Pass, private supplied-input device probe; sample playback unqualified |
| Original TGM Z80 startup, QSound commands and latch-NMI acknowledgement | Pass, private supplied-input device probe; runtime integrated, audible playback unqualified |
| Native COH-3002C reset through first installed-kernel initializer | Partial: A0000500 to KUSEG 00000598 executes and returns, zero interpreter instructions/blocks |
| Native kernel dispatchers and exception-vector installation | Pass, boot prefix only; original installer executes |
| Installed ROM-service native coverage | In progress; one COP1 service remains unsupported |
| Actual BIOS/game security exchanges | Not qualified |
| Alternate SPU bus request/completion semantics and timing | Unqualified hypothesis; an open accuracy gap distinct from the MCU exception |
| TGM identification screen after native BIOS startup | Pass, original game identification matches independent reference; title and gameplay pending |
| Full native BIOS handoff and playable TGM | Partial startup only; no controllable gameplay result |
| Runtime LLE sound, recomp-ui picker/input flow, persistence and owner playtest | Firmware runtime integrated; music/SFX, UI, persistence and owner checks pending |
| Shared PS1 runtime changes/regression qualification | Baseline recorded; candidate retail comparisons pending |

The fixture uses synthetic keys and inputs only. It tests the modeled protocol;
it is not independent original-hardware qualification. Reference sources and
limitations are listed in [BOARD_AUDIT.md](BOARD_AUDIT.md).

Reproduce with the device test commands in [README](../README.md). The same
fixture also passed a direct C11/O2 build with `-Wall -Wextra -Werror`.

The combined candidate has fifteen passing registered tests. These establish the
listed component contracts, not successful BIOS boot or gameplay. The strict
native boot installs and initializes the decoded kernel, executes its exception
installer and loaded programs, and calls the original TGM country-ROM entry at
`1FB80000`. Its generated native implementation returns to the loaded BIOS
program, then executes its runtime-patched kernel action. An independent
reference confirms the same kernel NOP patch. The shared compiler now recognizes
an exact bounded switch with a table-base LUI scheduled after its index scale;
the full overlay-discovery regression suite passes, and built native execution
passes the formerly uncovered `8006DCBC` tail. The guest then initializes the
EEPROM through timed byte writes. A captured display shows the original
"TETRIS THE GRAND MASTER / 980710 / JAPAN" identification, matching the reference.
The latest prefix reaches frame counter 1,639 with zero interpreted guest
instructions or blocks, stopping at another bounded switch case `800339F8`.
Coverage for that compiler scheduling form is in progress. The original guest
execution remains responsible for changing loaded bytes. Frame counts alone
are diagnostic evidence, not title/playability acceptance.
The generated BIOS contains no interpreter fallbacks; the runtime also refuses
dirty-RAM interpretation and PS1-specific unknown-dispatch rescue paths for this
board. The earlier run that used dirty-RAM interpretation is excluded from native
boot evidence.

The current expanded BIOS generation emits 218 functions and 2,475 dispatch
entries with zero interpreted functions. It skips the COP1 service at
`BFC02694` (first unsupported instruction `44801000` at `BFC026AC`). The native
runtime rejects an executed uncovered entry; the skipped service is an explicit
coverage gap, not a passing BIOS-completion result.

Kernel bytes are captured privately from the actual BIOS decoder. The decoder
continues to execute at runtime; the normal static-module pipeline supplies
native implementations guarded by the loaded executable bytes. Original inputs
remain unchanged. Neither captures nor generated guest code belong in Git.

See [the PS1 baseline](BOARD_COMPAT_BASELINE.md) for the known pre-existing test
failures and the representative consumers selected for compatibility checks.

An independent reference also reaches the early installed-driver GPU timeout.
That diagnostic alone is not evidence of a new defect. The reference exposes
GPUSTAT.13 high in progressive mode, consistent with the v2 GPU specification;
the ZN-2 profile now does the same. Video timing, rendering and full boot still
need qualification at comparable guest observations.
