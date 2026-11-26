#ifndef ZN2_IMAGE_STATE_H
#define ZN2_IMAGE_STATE_H
#include <stdint.h>
typedef struct Zn2ImageState {
    uint8_t *image[2],*original,*known;
    uint32_t size[2],pages;
    const uint8_t *staged;
    uint32_t staged_count;
} Zn2ImageState;
/* Original backing is borrowed. Reserve a baseline pool once; copy only pages
 * touched by host mods or an incoming snapshot. Disk inputs never change. */
int zn2_image_state_init(Zn2ImageState*,uint8_t*,uint32_t,uint8_t*,uint32_t);
void zn2_image_state_destroy(Zn2ImageState*);
int zn2_image_state_prepare_write(Zn2ImageState*,uint32_t offset,uint32_t bytes);
uint32_t zn2_image_state_bytes(const Zn2ImageState*);
int zn2_image_state_save(const Zn2ImageState*,uint8_t*,uint32_t);
int zn2_image_state_stage(Zn2ImageState*,const uint8_t*,uint32_t);
int zn2_image_state_commit(Zn2ImageState*);
#endif
