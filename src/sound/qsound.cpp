// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) Vas Crabb. All rights reserved.
// Adapted from MAME src/devices/sound/qsound.cpp at
// 182207084d1e54dad27d7e67df251f68b90195b3. See THIRD_PARTY_NOTICES.md.
#include "qsound.hpp"
#include "state_io.hpp"

namespace sonyzn2 {
void QSound::state(SoundStateIo &io) {
    io(rom_bank,rom_offset,command_address,command_data,new_data,pending,ready,
       shift,frame_shift,clock,old,word_ready,channel,words);
    dsp.state(io);
    if (io.reading() && channel>1) throw std::invalid_argument("Invalid QSound channel state");
}
QSound::QSound() {
    dsp.external_read=[this](u16 address){return read_sample(address);};
    dsp.parallel_read=[this](u16,u16){return read_parallel();};
    dsp.parallel_write=[this](u16 select,u16 data,u16){write_parallel(select,data);};
    dsp.output_clock=[this](int state){output_clock(state);};
}
void QSound::load(u8 const *firmware,size_t size,u8 const *samples,size_t sample_size) {
    if(!firmware || size!=0x6000 || !samples || !sample_size)
        throw std::invalid_argument("QSound requires its 24 KiB DSP firmware and sample ROM");
    for(size_t i=0;i<dsp.rom.size();++i)
        dsp.rom[i]=u16((u16(firmware[i*2])<<8)|firmware[i*2+1]);
    sample_rom=samples;
    sample_bytes=sample_size;
    reset();
}
void QSound::reset() {
    rom_bank=rom_offset=command_address=command_data=new_data=0;
    pending=false;
    ready=true;
    shift=frame_shift=0;
    clock=old=true;
    word_ready=false;
    channel=0;
    words=0;
    dsp.interrupt(false);
    dsp.reset();
}
void QSound::write(unsigned offset,u8 data) {
    switch(offset) {
    case 0: new_data=u16((new_data&0xff)|(u16(data)<<8)); break;
    case 1: new_data=u16((new_data&0xff00)|data); break;
    case 2:
        command_address=data;
        command_data=new_data;
        pending=true;
        ready=false;
        dsp.interrupt(true);
        break;
    default: throw std::invalid_argument("Unknown QSound command register");
    }
}
u16 QSound::read_sample(u16 address) {
    // The address on this read selects the bank for the NEXT read. Keep
    // the delayed bank even across a PIO write that changes the offset.
    u32 const physical=((u32(rom_bank)<<16)|rom_offset)&0xffffffU;
    u8 const byte=physical<sample_bytes?sample_rom[physical]:u8(0xff);
    rom_bank=u16((rom_bank&0x8000U)|(address&0x7fffU));
    return u16(byte)<<8; // The low eight physical data lines are grounded.
}
u16 QSound::read_parallel() {
    if(pending) {
        pending=false;
        dsp.interrupt(false);
        ready=true;
        return command_address;
    }
    return command_data;
}
void QSound::write_parallel(u16 select,u16 data) {
    rom_bank=u16((rom_bank&0x7fffU)|(select<<15));
    rom_offset=data;
}
void QSound::output_clock(int state) {
    if(bool(state)==clock) return;
    clock=bool(state);
    if(!clock) return;
    if(word_ready && !frame_shift && !dsp.ose_r()) {
        channel=unsigned(dsp.psel_r());
        frame_shift=0xffff;
    }
    if(frame_shift) {
        shift=u16((shift<<1)|(dsp.do_r()?1:0));
        frame_shift>>=1;
        if(!frame_shift) {
            ++words;
            sample(channel,s16(shift));
        }
    }
    bool const next_old=bool(dsp.old_r());
    word_ready=old&&!next_old;
    old=next_old;
}
} // namespace sonyzn2
