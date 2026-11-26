#ifndef ZN2_SOUND_H
#define ZN2_SOUND_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct Zn2Sound Zn2Sound;
/* Validated, converted, writable loaded images remain owned by the caller.
 * No exceptions cross this interface. Failure leaves a diagnostic in error. */
Zn2Sound *zn2_sound_create(const uint8_t *program,size_t program_size,
    const uint8_t *firmware,size_t firmware_size,const uint8_t *samples,size_t sample_size,
    char *error,size_t error_capacity);
void zn2_sound_destroy(Zn2Sound *sound);
int zn2_sound_reset(Zn2Sound *sound);
int zn2_sound_advance(Zn2Sound *sound,uint64_t board_ticks);
int zn2_sound_command(Zn2Sound *sound,uint8_t command);
int zn2_sound_mix(Zn2Sound *sound,int16_t *stereo,uint32_t frames);
const char *zn2_sound_error(const Zn2Sound *sound);
#ifdef __cplusplus
}
#endif
#endif
