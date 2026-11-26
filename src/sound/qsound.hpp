// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) Vas Crabb. All rights reserved.
// Standalone adaptation of MAME's QSound glue at
// 182207084d1e54dad27d7e67df251f68b90195b3. See THIRD_PARTY_NOTICES.md.
#pragma once
#include "dsp16a.hpp"
#include <cstddef>

namespace sonyzn2 {
class QSound {
public:
    QSound();
    QSound(QSound const&)=delete;
    QSound& operator=(QSound const&)=delete;
    // Images are already validated and converted by the archive loader.
    // Firmware words are big-endian after the manifest's swap16 operation.
    void load(u8 const *firmware,size_t firmware_size,
              u8 const *samples,size_t sample_size);
    void reset();
    void state(SoundStateIo &io);
    void run(unsigned machine_cycles) { dsp.run(machine_cycles); }
    void write(unsigned offset,u8 data);
    u8 status() const { return ready?0x80:0; }
    u16 pc() const { return dsp.pc(); }
    u64 cycles() const { return dsp.cycles(); }
    u16 ram(u16 address) const { return dsp.ram(address); }
    u64 recovered_words() const { return words; }
    // One completed channel word at its actual DSP serial output edge.
    std::function<void(unsigned,s16)> sample=[](unsigned,s16){};
private:
    Dsp16A dsp;
    u8 const *sample_rom=nullptr;
    size_t sample_bytes=0;
    u16 rom_bank=0,rom_offset=0,command_address=0,command_data=0,new_data=0;
    bool pending=false,ready=true;
    u16 shift=0,frame_shift=0;
    bool clock=true,old=true,word_ready=false;
    unsigned channel=0;
    u64 words=0;
    u16 read_sample(u16 address);
    u16 read_parallel();
    void write_parallel(u16 select,u16 data);
    void output_clock(int state);
};
} // namespace sonyzn2
