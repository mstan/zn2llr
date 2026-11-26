// SPDX-License-Identifier: BSD-3-Clause
#include "sound_board.hpp"
#include "state_io.hpp"

namespace sonyzn2 {
void SoundBoard::state(SoundStateIo &io) {
    u32 magic=0x31534e5au; // ZNS1
    io(magic);
    if (magic!=0x31534e5au) throw std::invalid_argument("Unknown ZN sound state format");
    qsound.state(io);
    io(cpu.pc,cpu.sp,cpu.ix,cpu.iy,cpu.mem_ptr,
       cpu.a,cpu.b,cpu.c,cpu.d,cpu.e,cpu.h,cpu.l,
       cpu.a_,cpu.b_,cpu.c_,cpu.d_,cpu.e_,cpu.h_,cpu.l_,cpu.f_,cpu.i,cpu.r,
       cpu.iff_delay,cpu.interrupt_mode,cpu.int_data);
    u16 flags=u16(cpu.sf | (cpu.zf<<1) | (cpu.yf<<2) | (cpu.hf<<3) |
        (cpu.xf<<4) | (cpu.pf<<5) | (cpu.nf<<6) | (cpu.cf<<7) |
        (cpu.iff1<<8) | (cpu.iff2<<9) | (cpu.halted<<10) |
        (cpu.int_pending<<11) | (cpu.nmi_pending<<12));
    io(flags);
    if (io.reading()) {
        if (flags&~0x1fffu || cpu.interrupt_mode>2 || cpu.iff_delay>2)
            throw std::invalid_argument("Invalid Z80 execution state");
        cpu.sf=flags&1; cpu.zf=(flags>>1)&1; cpu.yf=(flags>>2)&1; cpu.hf=(flags>>3)&1;
        cpu.xf=(flags>>4)&1; cpu.pf=(flags>>5)&1; cpu.nf=(flags>>6)&1; cpu.cf=(flags>>7)&1;
        cpu.iff1=(flags>>8)&1; cpu.iff2=(flags>>9)&1; cpu.halted=(flags>>10)&1;
        cpu.int_pending=(flags>>11)&1; cpu.nmi_pending=(flags>>12)&1;
        // Only instruction-relative T-state deltas are observed by this
        // adapter. Absolute time lives in z80_cycles, independent of ulong.
        cpu.cyc=step_counter=0;
    }
    io(ram,bank,latch,latch_pending,now,z80_cycles,next_irq,pcm_frame,
       qsound_commands,command_reads,dac);
    if (io.reading() && bank>15) throw std::invalid_argument("Invalid Z80 bank state");
    u32 count=u32(events.size());
    io(count);
    if (count>262144 || (io.reading() && count>io.remaining()/11u))
        throw std::invalid_argument("Invalid QSound output queue size");
    if (io.reading()) {
        events.clear();
        u64 previous=0;
        for (u32 i=0;i<count;++i) {
            SampleEvent event{}; u8 channel=0;
            io(event.cycle,channel,event.value);
            if (channel>1 || event.cycle<previous || event.cycle>qsound.cycles())
                throw std::invalid_argument("Invalid QSound serial output event");
            event.channel=channel;
            previous=event.cycle;
            events.push_back(event);
        }
    } else {
        for (auto &event:events) {
            u8 channel=u8(event.channel);
            io(event.cycle,channel,event.value);
        }
    }
}

SoundBoard::SoundBoard() {
    qsound.sample=[this](unsigned channel,s16 value){
        if(channel>1) throw std::runtime_error("Invalid QSound DAC channel");
        if(events.size()>=262144)
            throw std::runtime_error("QSound output is not being consumed");
        events.push_back({qsound.cycles(),channel,value});
    };
    reset();
}
void SoundBoard::load(u8 const *code,size_t size,u8 const *firmware,size_t firmware_size,
                      u8 const *samples,size_t sample_size) {
    if(!code || size!=0x40000)
        throw std::invalid_argument("ZN sound requires its 256 KiB program region");
    program=code;
    program_bytes=size;
    qsound.load(firmware,firmware_size,samples,sample_size);
    reset();
}
void SoundBoard::reset() {
    z80_init(&cpu);
    cpu.userdata=this;
    cpu.read_byte=[](void *context,u16 a){return static_cast<SoundBoard*>(context)->read(a);};
    cpu.write_byte=[](void *context,u16 a,u8 v){static_cast<SoundBoard*>(context)->write(a,v);};
    cpu.port_in=[](z80 *z,u8 a){return static_cast<SoundBoard*>(z->userdata)->port(a);};
    cpu.port_out=[](z80*,u8,u8){}; // no output ports are connected
    ram.fill(0);
    bank=latch=0;
    latch_pending=false;
    now=z80_cycles=pcm_frame=qsound_commands=command_reads=0;
    next_irq=32000;
    step_counter=0;
    events.clear();
    dac[0]=dac[1]=0;
    qsound.reset();
}
void SoundBoard::sync_dsp(u64 z80_time) {
    // 30 MHz DSP machine clock / 8 MHz Z80 T-state clock, without drift.
    u64 const target=(z80_time/4)*15+((z80_time%4)*15)/4;
    while(qsound.cycles()<target) {
        unsigned const batch=unsigned(std::min<u64>(target-qsound.cycles(),1000000));
        qsound.run(batch);
    }
}
void SoundBoard::advance(u64 ticks) {
    if(ticks<now) throw std::runtime_error("ZN sound clock moved backwards");
    if(!program) throw std::runtime_error("ZN sound program was not loaded");
    u64 const target=(ticks/25)*2+((ticks%25)*2)/25; // 100 MHz -> 8 MHz
    while(z80_cycles<target) {
        if(z80_cycles>=next_irq) {
            z80_gen_int(&cpu,0xff); // held until accepted, as the reference
            next_irq+=32000;
        }
        sync_dsp(z80_cycles);
        step_counter=cpu.cyc;
        z80_step(&cpu);
        unsigned long const elapsed=cpu.cyc-step_counter; // handles counter wrap
        if(!elapsed) throw std::runtime_error("Z80 instruction consumed no clock");
        z80_cycles+=elapsed;
    }
    // Instruction boundaries are atomic for this standalone Z80 core. DSP
    // work at bus callbacks is synchronized to that instruction's T-state
    // accounting; an instruction may straddle the requested board boundary.
    u64 const dsp_target=(ticks/10)*3+((ticks%10)*3)/10;
    while(qsound.cycles()<dsp_target)
        qsound.run(unsigned(std::min<u64>(dsp_target-qsound.cycles(),1000000)));
    now=ticks;
}
u8 SoundBoard::read(u16 address) {
    if(address<0x8000) return program?program[address]:u8(0xff);
    if(address<0xc000) {
        size_t const physical=0x8000+size_t(bank)*0x4000+(address-0x8000);
        return physical<program_bytes?program[physical]:u8(0xff);
    }
    if(address==0xd007) {
        sync_dsp(z80_cycles+(cpu.cyc-step_counter));
        return qsound.status();
    }
    if(address>=0xf000) return ram[address-0xf000];
    return 0xff; // unconnected memory reads
}
void SoundBoard::write(u16 address,u8 value) {
    if(address>=0xd000 && address<=0xd002) {
        sync_dsp(z80_cycles+(cpu.cyc-step_counter));
        qsound.write(address-0xd000,value);
        if(address==0xd002) ++qsound_commands;
    } else if(address==0xd003) {
        bank=value&15;
    } else if(address>=0xf000) {
        ram[address-0xf000]=value;
    }
    // ROM and unconnected writes do not change memory.
}
u8 SoundBoard::port(u8 address) {
    if(address) return 0xff;
    latch_pending=false;
    ++command_reads;
    return latch;
}
void SoundBoard::command(u8 data) {
    latch=data;
    if(!latch_pending) z80_gen_nmi(&cpu);
    latch_pending=true;
}
void SoundBoard::mix(s16 *stereo,unsigned frames) {
    if(!stereo && frames) throw std::invalid_argument("Missing PCM output");
    for(unsigned i=0;i<frames;++i) {
        // 30,000,000/44,100 = 100,000/147. Preserve the DAC's sample-and-
        // hold output at each host sample; no integer-rate approximation.
        u64 const cycle=(pcm_frame/147)*100000+((pcm_frame%147)*100000)/147;
        while(!events.empty() && events.front().cycle<=cycle) {
            auto const event=events.front(); events.pop_front();
            dac[event.channel]=event.value;
        }
        for(unsigned channel=0;channel<2;++channel)
            stereo[i*2+channel]=s16(std::clamp<int>(int(stereo[i*2+channel])+dac[channel],-32768,32767));
        ++pcm_frame;
    }
}
} // namespace sonyzn2
