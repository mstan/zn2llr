#include "zn2/sound.h"
#include "sound_board.hpp"
#include <cstdio>
#include <memory>

struct Zn2Sound {
    sonyzn2::SoundBoard board;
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
        sound->board.load(program,program_size,firmware,firmware_size,samples,sample_size);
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
    return checked(sound,[&]{sound->board.reset();});
}
int zn2_sound_advance(Zn2Sound *sound,uint64_t ticks) {
    return checked(sound,[&]{sound->board.advance(ticks);});
}
int zn2_sound_command(Zn2Sound *sound,uint8_t command) {
    return checked(sound,[&]{sound->board.command(command);});
}
int zn2_sound_mix(Zn2Sound *sound,int16_t *stereo,uint32_t frames) {
    return checked(sound,[&]{sound->board.mix(stereo,frames);});
}
const char *zn2_sound_error(const Zn2Sound *sound) {
    return sound?sound->error:"ZN sound was not initialized";
}
}
