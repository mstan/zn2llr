// SPDX-License-Identifier: BSD-3-Clause
#pragma once
#include "qsound.hpp"
extern "C" {
#include "../../third_party/superzazu/z80.h"
}
#include <deque>

namespace sonyzn2 {
// Capcom ZN sound board: 8 MHz Z80, 60 MHz DSP source clock (two source
// clocks per machine cycle), 250 Hz held IRQ and an edge-triggered NMI latch.
// Device references: pinned MAME zn.cpp/qsound.cpp; see THIRD_PARTY_NOTICES.md.
class SoundBoard {
public:
    SoundBoard();
    SoundBoard(SoundBoard const&)=delete;
    SoundBoard& operator=(SoundBoard const&)=delete;
    void load(u8 const *program,size_t program_size,u8 const *firmware,size_t firmware_size,
              u8 const *samples,size_t sample_size);
    void reset();
    void advance(u64 board_ticks); // absolute ticks of the 100 MHz board clock
    void command(u8 data);
    void mix(s16 *stereo,unsigned frames); // adds independent QSound DAC output
    void state(SoundStateIo &io);
    u64 commands() const { return qsound_commands; }
    u64 latch_reads() const { return command_reads; }
    u64 samples() const { return qsound.recovered_words(); }
    u16 pc() const { return cpu.pc; }
private:
    struct SampleEvent { u64 cycle; unsigned channel; s16 value; };
    z80 cpu{};
    QSound qsound;
    u8 const *program=nullptr;
    size_t program_bytes=0;
    std::array<u8,4096> ram{};
    u8 bank=0,latch=0;
    bool latch_pending=false;
    u64 now=0,z80_cycles=0,next_irq=32000,pcm_frame=0;
    u64 qsound_commands=0,command_reads=0;
    unsigned long step_counter=0;
    std::deque<SampleEvent> events;
    s16 dac[2]={};
    void sync_dsp(u64 z80_time);
    u8 read(u16 address);
    void write(u16 address,u8 value);
    u8 port(u8 address);
};
} // namespace sonyzn2
