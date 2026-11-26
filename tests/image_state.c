#ifdef NDEBUG
#undef NDEBUG
#endif
#include "image_state.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    uint8_t a[4096],b[4096],c[4096],d[4096],wire[4116],empty[16],bad[4116];
    memset(a,1,sizeof a);memset(b,2,sizeof b);memcpy(c,a,sizeof a);memcpy(d,b,sizeof b);
    Zn2ImageState source={0},target={0};
    assert(zn2_image_state_init(&source,a,sizeof a,b,sizeof b));
    assert(zn2_image_state_init(&target,c,sizeof c,d,sizeof d));
    assert(zn2_image_state_bytes(&source)==16);
    assert(zn2_image_state_save(&source,empty,sizeof empty));
    assert(zn2_image_state_prepare_write(&source,7,1));a[7]=0xa5;
    assert(zn2_image_state_bytes(&source)==sizeof wire);
    assert(zn2_image_state_save(&source,wire,sizeof wire));
    assert(!zn2_image_state_prepare_write(&source,8191,2));
    assert(zn2_image_state_prepare_write(&target,4097,1));d[1]=0xbb;
    assert(zn2_image_state_stage(&target,wire,sizeof wire));
    assert(c[7]==1 && d[1]==0xbb); /* Validation changes no live bytes. */
    assert(zn2_image_state_commit(&target));
    assert(!memcmp(a,c,sizeof a) && !memcmp(b,d,sizeof b));
    assert(!zn2_image_state_commit(&target));
    memcpy(bad,wire,sizeof bad);bad[0]^=1;
    assert(!zn2_image_state_stage(&target,bad,sizeof bad));
    assert(!zn2_image_state_commit(&target) && c[7]==0xa5);
    assert(!zn2_image_state_stage(&target,wire,sizeof wire-1));
    assert(zn2_image_state_stage(&target,empty,sizeof empty));
    assert(zn2_image_state_commit(&target));
    assert(c[7]==1 && d[1]==2 && zn2_image_state_bytes(&target)==16);
    zn2_image_state_destroy(&source);zn2_image_state_destroy(&target);
    puts("Loaded image deltas restore across histories, validate before mutation and roll back to originals");
    return 0;
}
