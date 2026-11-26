# Capcom Sony ZN-2 board audit

The first target is COH-3002C. The PSXRecomp extension starts from
`f35e7da7094b1db70cb228eda879c9dce3623e4c` under `external/psxrecomp`;
the submodule records the integrated engine revision.
Board-specific devices live in sonyzn2; PS1 CPU/GTE/GPU/SPU mechanisms remain
owned by PSXRecomp.

## Undumped motherboard MCU

`78081g503.ic655` is marked `NO_DUMP` in the reference board definition.
The MCU provider executes a deterministic serial protocol model, not original
MCU firmware. This qualification is part of the compiled provider identity
(`zn2_mcu_implementation`) and `sonyzn2-board.json` in each CMake build.

The model derives from MAME revision
`182207084d1e54dad27d7e67df251f68b90195b3`, `src/mame/sony/znmcu.cpp`:

- Active-low selection starts a 50 microsecond ready delay.
- DSR pulses low for 5 microseconds, with another ready delay between bytes.
- Data shifts least-significant bit first on falling serial-clock edges.
- The leading byte combines payload length and the low four DIP bits.
- Analog mode has eight bytes; trackball mode packs four 12-bit differences
  into six bytes; digital mode has one payload byte.

These protocol observations do not establish the physical MCU's instruction
timing, undocumented commands, or analog behavior on original hardware. The
default digital payload and mode-selection wiring follow the reference and
need qualification through actual BIOS/game execution.

CAT702 uses both independently supplied eight-byte key identities. Its serial
transform/edge behavior derives from the same revision's
`src/devices/machine/cat702.cpp`; no key bytes are part of source control.

## Parallel EEPROM and native persistence

The AT28C16 maps 2 KiB of byte-addressable nonvolatile storage at `1FAF0000`.
Byte programming follows the fast 200 microsecond variant in the
[Atmel datasheet, revision 0540B-10/98](https://ww1.microchip.com/downloads/en/DeviceDoc/doc0540.pdf)
and the pinned reference's `src/devices/machine/at28c16.cpp`.
DQ7 is complemented while programming; writes during that interval are ignored.
Other busy-read bits follow the reference because the physical device leaves
them undefined. A9/OE 12 V identification and erase modes are not board-mapped.
The physical part's speed grade and power-loss behavior are not qualified.

The provider binds `eeprom.nv` in the launcher's resolved per-game save directory.
Existing malformed files refuse startup without replacement. A normal shutdown
publishes complete dirty bytes using the shared atomic file writer; host paths
are separate from serialized device state. Isolated component tests and original
guest initialization writes pass. Game settings, scores and close/relaunch
behavior still require built gameplay qualification.

## Reference limitations to resolve at the actual observer

The reference ZN driver includes a toggling `zn2_spu_hack_r` and unknown/no-op
register mappings. These are not proof of hardware behavior. The BIOS startup
write at `BFC0610C` reaches `1FA30000`; that aperture provisionally follows the
reference's no-op write behavior, with its physical purpose still unidentified.
Both `1FA30000` and `1FA40000` read as zero at 8/16/32-bit widths in the
independent reference; the provisional provider matches those observations.
The unidentified `1FB20000` read aperture follows its reference all-ones result.
Neither is a security acknowledgement or a fabricated device-completion event.
The SPU read-toggle hack has not been adopted. The native BIOS program's
`800552E8` read discards a value from `1FA51C00..1FA51DFF`, polls
`1FA60000.3` until set, then reads the real SPU register. Only this status
observer was found in the loaded program. The bring-up provider infers a
request/completion synchronizer: the alternate read starts a request, which
completes on the next 33.8688 MHz SPU clock edge. Repeated status reads are
side-effect-free. Request/start/completion semantics and physical latency are
both unqualified hypotheses. Passing the software poll proves progress, not
hardware fidelity; this seam is an open accuracy acceptance gap independent of
the owner-approved MCU exception. No additional public physical
description was found beyond the reference's unknown-function workaround.
Keep this limitation in build information and qualify the actual SPU reads and
audio separately. The original CPU, Z80 and QSound DSP firmware still execute.

The reference starts with 4 MiB main RAM and 2 MiB VRAM. Its 100 MHz CPU source
clock is not an instruction-retirement-rate assertion. The target-local runtime
profile currently uses 50 MHz CPU cycles, a 100 MHz board timeline and the
separate 33.8688 MHz SIO clock. Software VRAM addressing and rational clock
conversion have component coverage; exact clock/video behavior and hardware
renderers still need qualification. Original native BIOS startup and scripted
live TGM play now pass through the software renderer; see
[individual validation results](VALIDATION.md). These runs do not establish
original-hardware timing or complete mechanics/audio acceptance.

SIO0 uses the shared PSX wire transport with the board's actual serial chain.
Register/FIFO behavior follows [PSX-SPX SIO documentation](https://psx-spx.consoledev.net/serialinterfacessio/);
chain wiring and clock edges follow the pinned MAME ZN and PSX SIO sources.
The two CAT702 devices and MCU share TXD/clock and contribute to the wired RXD
line; MCU DSR transitions raise the SIO interrupt through the guest scheduler.
Parity and alternate clock polarity remain explicit unsupported cases.
Synthetic transport tests are not qualification of the BIOS security exchange.
