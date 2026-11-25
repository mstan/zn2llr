# Capcom Sony ZN-2 board audit

The first target is COH-3002C. PSXRecomp is pinned at
`f35e7da7094b1db70cb228eda879c9dce3623e4c` under `external/psxrecomp`.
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

## Reference limitations to resolve at the actual observer

The reference ZN driver includes a toggling `zn2_spu_hack_r` and unknown/no-op
register mappings. These are not proof of hardware behavior and have not been
adopted as faithful device implementations. Compare the first BIOS observation
at those seams and model the actual clock/status contract where needed.

The reference starts with 4 MiB main RAM and 2 MiB VRAM. Its 100 MHz CPU source
clock is not an instruction-retirement-rate assertion. Clock conversion and
GPU geometry still require implementation and qualification in the shared
runtime. No playable BIOS/game result is claimed by these device sources.
