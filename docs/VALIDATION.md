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
| Portable board-device state codec and atomic invalid-input rejection | Pass, component check; required runtime snapshot provider integrated |
| Z80/QSound/DSP state and exact audio continuation | Pass, supplied-firmware probe: 44,100 following stereo frames and full device state match |
| Required system snapshot transport and LLE owning-stack restore bridge | Pass, registry and actual fiber-switch/retirement fixtures |
| Current-build save/load during BIOS-started TGM gameplay | Pass, save/load completion statuses, field/timer restore captures and subsequent native play; local rewind transport also passes, broader rollback qualification remains open |
| Native module CRC guards over banked ROM, mixed spans, patches and rollback | Pass, synthetic; device reads are not used for code identity |
| Guarded host writes to loaded ROM, whole-plan refusal and image history restore | Pass, actual declarative mod and current-build save/load; original disk images remain unchanged |
| PS1/ZN-2 progressive field and interlace GPU status observations | Pass, production reader fixture; PS1 observation preserved |
| Original QSound DSP firmware initialization, stereo serial output and command storage | Pass, private supplied-input device probe; sample playback unqualified |
| Original TGM Z80 startup, QSound commands and latch-NMI acknowledgement | Pass, private supplied-input device probe; runtime integrated, audible playback unqualified |
| Native COH-3002C reset, installed kernel and original game handoff | Pass, original reset through live TGM with zero interpreted MIPS blocks/instructions |
| Native kernel dispatchers and exception-vector installation | Pass on the BIOS-started TGM route; original installer executes |
| Installed ROM-service native coverage | Executed TGM route passes; one unused COP1 service remains an explicit coverage gap |
| Actual BIOS/game security exchanges | Functional original BIOS/game startup passes; original-hardware signal timing is not qualified |
| Alternate SPU bus request/completion semantics and timing | Unqualified hypothesis; an open accuracy gap distinct from the MCU exception |
| TGM identification screen after native BIOS startup | Pass, original game identification matches independent reference |
| Native software display sequence through ARIKA, QSound/Capcom and credits | Pass, captured guest displays match reference scenes |
| Scripted coin/start through live single-player gameplay | Pass, title shows Credit 1; start reaches Ready and an active field with placed pieces and advancing level |
| Full native BIOS handoff and playable TGM | Native startup, scripted play, double-clear/scoring and Game Over/restart pass; physical controls and individual owner acceptance remain open |
| Original archive/DSP validation and recomp-ui setup through normal Play | Pass, app-native model actions and captured launcher screens; native dialog interaction and physical controls need owner review |
| Single-player recording and independent fresh-profile playback | Pass, 3,180/3,180 frames, 54 matching digests and zero differing RAM pages; initial snapshot includes existing native EEPROM |
| Local rewind history, selection and required image/device restore | Pass, headless board run: earlier selection restores the guest clock and removes a later loaded-ROM marker; gameplay filmstrip review remains open |
| Original lock, double-clear, score and level update | Pass, prepared RAM field plus ordinary soft drop: points 0 to 108 and level 1 to 3; counters and success flags untouched |
| Original top-out, Game Over, credit and new-game flow | Pass, raised garbage with an open column invokes Game Over; Coin/Start reaches Ready with reset score/level |
| Service menu and prepared native review states | Pass, original TEST MENU reached; individual owner observations remain pending |
| Runtime LLE sound, persistence and owner playtest | Firmware runtime and native EEPROM file round trips pass; audible fidelity, guest settings/scores and owner checks pending |
| Shared PS1 runtime changes/regression qualification | Matched X4/Tomba HLE workloads each finish 4,000 frames and save/load; baseline setup repairs and scope are recorded separately |

The fixture uses synthetic keys and inputs only. It tests the modeled protocol;
it is not independent original-hardware qualification. Reference sources and
limitations are listed in [BOARD_AUDIT.md](BOARD_AUDIT.md).

Reproduce with the device test commands in [README](../README.md). The same
fixture also passed a direct C11/O2 build with `-Wall -Wextra -Werror`.

The combined candidate has twenty-one passing registered tests. These establish the
listed component contracts; built-game evidence is separate. Native execution
runs the original BIOS decoder, installed kernel and exception vectors, the
guest's runtime-patched kernel action, the original country-ROM entry and the
loaded game. The independent reference confirms the same kernel NOP patch.

The software startup captures match the original game identification, ARIKA,
QSound/Capcom and credits scenes. The scripted coin/start/movement workload
completes 3,600 frames (final counter 3,601). Final exit diagnostics report zero
interpreted guest blocks or instructions. Captures show Credit 1, Ready, falling
and placed pieces, and level progression. Later prepared-field checks exercise
the original lock, double-clear/scoring and Game Over/restart handlers, as
listed above. Physical controls, audible fidelity and individual owner
acceptance remain open.

The integrated state candidate saves during live gameplay at frame 2,832 and
loads after frame 3,232. Both operations complete successfully; the field and
timer return to the saved scene, then continue through the finite frame-3,600
workload. Final diagnostics again report zero interpreted blocks/instructions.
The original BIOS creates three thread contexts. State restoration waits until
suspended threads have committed their guest contexts, returns to the scheduler's
owning host stack, then discards old native continuations. Guest BIOS thread
selection remains LLE. The original-input identity and complete board, Z80,
QSound and DSP device state are required snapshot data, independent of mods.
This is a current-build save/load result, not complete rollback qualification.

The normal player-input route validates the original BIOS ZIP, game ZIP and
QSound DSP binary, assembles private regions, and starts through recomp-ui's
Play action. Required missing inputs disable Continue and Play. Input/replay
recording is a separate visible mod enabled by default. A BIOS-started run
with a non-erased native EEPROM records 3,180 frames before an explicit state
load ends the recording. Playback in a fresh profile restores the initial
snapshot and finishes in sync: all 54 digests match, with no differing RAM
pages and no interpreted guest instructions. Two-player recording is explicitly
unsupported; this result does not qualify physical controls or every mechanic.

The loaded-image mod candidate applies two guarded writes in erased country-ROM
padding, saves, changes one patched page and an additional page through the host
write API, then loads. Both the original patched values and the untouched third
page return. A separate run with one wrong expected byte refuses the entire
plan without changing either location. Both finite runs finish with zero
interpreted blocks/instructions. Image snapshots store changed pages against
the original loaded input; guest writes retain the board's hardware ROM
behavior. Current-build states do not promise compatibility with older builds.

The same built candidate also collects fifty local rewind points, opens the
existing filmstrip, selects an earlier point and restores it. Guest CPU cycles
return from 2,421,025,501 to 2,307,017,227, and a later write in erased ROM
padding returns to its original byte. The diagnostic host frame counter remains
monotonic. The finite headless run continues with zero interpreted instructions.
This is required board-state transport evidence, not a human gameplay or audio
judgment.

The local packaged candidate also passes a cold launch from fresh settings:
recomp-ui accepts the original ZIPs and DSP input, preserves the title's software
renderer default, and Play executes the original BIOS through live TGM. Ordinary
coin/start/movement/drop inputs reach frame 3,301 with four locked cells and no
interpreted MIPS instructions. This run uses the normal launcher invocation,
without renderer or board-input command-line overrides. Current-build review
states were refreshed for the same binary and loaded, paused and resumed.
Individual owner audio, physical/P2 controls, rewind presentation and native
guest settings/scores observations remain pending.

Shared compiler corrections cover bounded-switch base scheduling and proven
transfers from one final root into another root's owned interior, including the
game's coroutine scheduler. The full overlay-discovery and raw-module regression
checks pass, including producer-boundary, unreachable-transfer and delay-slot
rejections. The original guest remains responsible for changing loaded bytes;
original on-disk inputs stay unchanged. Frame counts alone are diagnostic
evidence, not complete playability acceptance.

The shared unattended-capture path previously forced OpenGL over an explicit
software selection. It now preserves the software choice and uses the existing
composed SDL readback path. Vulkan capture is explicitly unavailable rather than
silently switching renderers. ZN-2's OpenGL run produces black logo/credits
captures, while software renders them correctly; OpenGL is not a qualified
board backend. The software startup run contains 40 seconds of nonzero stereo
PCM from the integrated sound path. A signal alone does not establish correct
music, effects, mixing or timing.
These historical native-only measurements used a runtime that stopped at a native
coverage miss. The shared board provider now permits the ordinary interpreted
fallback, including valid live-image mods; only an explicit QA build stops on a
miss. PS1-specific unknown-dispatch rescue paths remain disabled for this board.
The earlier interpreted run remains separate from native-only boot evidence.

The current expanded BIOS generation emits 218 functions and 2,475 dispatch
entries with zero interpreted functions. It skips the COP1 service at
`BFC02694` (first unsupported instruction `44801000` at `BFC026AC`). The native
coverage gap remains explicit. An uncovered entry can execute through the normal
fallback; these old measurements do not qualify the new engine pin.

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
