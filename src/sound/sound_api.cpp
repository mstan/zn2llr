#include "zn2/sound.h"
#include "sound_board.hpp"
#include "state_io.hpp"
#include <cstdio>
#include <memory>

struct Zn2Sound {
    std::unique_ptr<sonyzn2::SoundBoard> board=std::make_unique<sonyzn2::SoundBoard>();
    std::unique_ptr<sonyzn2::SoundBoard> staged;
    bool staged_valid=false;
    const uint8_t *program=nullptr,*firmware=nullptr,*samples=nullptr;
    size_t program_size=0,firmware_size=0,sample_size=0;
    char error[256]={};
};
template<class F> static int checked(Zn2Sound *sound,F function) noexcept {
    if(!sound) return 0;
    try {function();sound->error[0]=0;return 1;}
    catch(std::exception const &error) {
        std::snprintf(sound->error,sizeof sound->error,"%s",error.what());return 0;
    }
    catch(...) {
        std::snprintf(sound->error,sizeof sound->error,"Unexpected ZN sound failure");return 0;
    }
}
extern "C" {
Zn2Sound *zn2_sound_create(const uint8_t *program,size_t program_size,
    const uint8_t *firmware,size_t firmware_size,const uint8_t *samples,size_t sample_size,
    char *error,size_t capacity) {
    try {
        auto sound=std::make_unique<Zn2Sound>();
        sound->board->load(program,program_size,firmware,firmware_size,samples,sample_size);
        sound->program=program; sound->program_size=program_size;
        sound->firmware=firmware; sound->firmware_size=firmware_size;
        sound->samples=samples; sound->sample_size=sample_size;
        if(error && capacity) error[0]=0;
        return sound.release();
    } catch(std::exception const &failure) {
        if(error && capacity) std::snprintf(error,capacity,"%s",failure.what());
    } catch(...) {
        if(error && capacity) std::snprintf(error,capacity,"Unexpected ZN sound initialization failure");
    }
    return nullptr;
}
void zn2_sound_destroy(Zn2Sound *sound) {delete sound;}
int zn2_sound_reset(Zn2Sound *sound) {
    return checked(sound,[&]{sound->staged_valid=false;sound->staged.reset();sound->board->reset();});
}
int zn2_sound_advance(Zn2Sound *sound,uint64_t ticks) {
    return checked(sound,[&]{sound->board->advance(ticks);});
}
int zn2_sound_command(Zn2Sound *sound,uint8_t command) {
    return checked(sound,[&]{sound->board->command(command);});
}
int zn2_sound_mix(Zn2Sound *sound,int16_t *stereo,uint32_t frames) {
    return checked(sound,[&]{sound->board->mix(stereo,frames);});
}
uint32_t zn2_sound_state_bytes(Zn2Sound *sound) {
    uint32_t size=0;
    checked(sound,[&]{
        PstW w; pst_w_init(&w,nullptr,0);
        sonyzn2::SoundStateIo io(w); sound->board->state(io);
        if (w.written>4u*1024u*1024u) throw std::runtime_error("ZN sound state exceeds its bound");
        size=uint32_t(w.written);
    });
    return size;
}
int zn2_sound_state_save(Zn2Sound *sound,uint8_t *out,uint32_t size) {
    return checked(sound,[&]{
        if (!out || !size || size!=zn2_sound_state_bytes(sound))
            throw std::invalid_argument("Wrong ZN sound state size");
        PstW w; pst_w_init(&w,out,size);
        sonyzn2::SoundStateIo io(w); sound->board->state(io);
        if (w.written!=size) throw std::runtime_error("ZN sound state size changed");
    });
}
int zn2_sound_state_stage(Zn2Sound *sound,const uint8_t *data,uint32_t size) {
    return checked(sound,[&]{
        sound->staged_valid=false;
        sound->staged.reset();
        if (!data || !size || size>4u*1024u*1024u)
            throw std::invalid_argument("Invalid ZN sound state size");
        auto candidate=std::make_unique<sonyzn2::SoundBoard>();
        candidate->load(sound->program,sound->program_size,sound->firmware,sound->firmware_size,
                        sound->samples,sound->sample_size);
        PstR r; pst_r_init(&r,data,size);
        sonyzn2::SoundStateIo io(r); candidate->state(io);
        if (r.p!=r.end) throw std::invalid_argument("Trailing ZN sound state bytes");
        sound->staged=std::move(candidate);
        sound->staged_valid=true;
    });
}
int zn2_sound_state_commit(Zn2Sound *sound) {
    if (!sound || !sound->staged || !sound->staged_valid) return 0;
    sound->board.swap(sound->staged);
    sound->staged_valid=false;
    // Keep the prior object until the next stage/reset/destruction, so commit
    // does not allocate or free any storage during the restore boundary.
    return 1;
}
const char *zn2_sound_error(const Zn2Sound *sound) {
    return sound?sound->error:"ZN sound was not initialized";
}
}
