#include "image_state.h"
#include "pst_wire.h"
#include <stdlib.h>
#include <string.h>
#define PAGE_BYTES 4096u
#define HEADER_BYTES 16u
#define RECORD_BYTES (4u+PAGE_BYTES)
static uint32_t index_at(const uint8_t *p) {
    return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}
static uint8_t *page(const Zn2ImageState *s,uint32_t index) {
    uint32_t offset=index*PAGE_BYTES;
    return offset<s->size[0]?s->image[0]+offset:s->image[1]+offset-s->size[0];
}
static void remember(Zn2ImageState *s,uint32_t index) {
    if (!s->known[index]) {
        memcpy(s->original+index*PAGE_BYTES,page(s,index),PAGE_BYTES);
        s->known[index]=1;
    }
}
int zn2_image_state_init(Zn2ImageState *s,uint8_t *a,uint32_t na,uint8_t *b,uint32_t nb) {
    if (!s || !a || !b || !na || !nb || na%PAGE_BYTES || nb%PAGE_BYTES ||
        (uint64_t)na+nb>128u*1024u*1024u) return 0;
    memset(s,0,sizeof *s);
    s->image[0]=a;s->size[0]=na;s->image[1]=b;s->size[1]=nb;
    s->pages=(na+nb)/PAGE_BYTES;
    s->original=(uint8_t*)malloc((size_t)na+nb);
    s->known=(uint8_t*)calloc(s->pages,1);
    if (!s->original || !s->known) {zn2_image_state_destroy(s);return 0;}
    return 1;
}
void zn2_image_state_destroy(Zn2ImageState *s) {
    if (!s) return;
    free(s->original);free(s->known);memset(s,0,sizeof *s);
}
int zn2_image_state_prepare_write(Zn2ImageState *s,uint32_t offset,uint32_t bytes) {
    if (!s || !s->known || !bytes || (uint64_t)offset+bytes>s->size[0]+s->size[1]) return 0;
    const uint32_t last=(offset+bytes-1u)/PAGE_BYTES;
    for (uint32_t p=offset/PAGE_BYTES;p<=last;++p) remember(s,p);
    return 1;
}
static int changed(const Zn2ImageState *s,uint32_t p) {
    return s->known[p] && memcmp(s->original+p*PAGE_BYTES,page(s,p),PAGE_BYTES);
}
uint32_t zn2_image_state_bytes(const Zn2ImageState *s) {
    uint32_t bytes=HEADER_BYTES;
    if (!s || !s->known) return 0;
    for (uint32_t p=0;p<s->pages;++p) if (changed(s,p)) bytes+=RECORD_BYTES;
    return bytes;
}
int zn2_image_state_save(const Zn2ImageState *s,uint8_t *out,uint32_t size) {
    PstW w;
    if (!out || !size || size!=zn2_image_state_bytes(s)) return 0;
    pst_w_init(&w,out,size);
    if (!pst_w_u32(&w,0x31474d49u) || !pst_w_u32(&w,1) ||
        !pst_w_u32(&w,s->pages) || !pst_w_u32(&w,(size-HEADER_BYTES)/RECORD_BYTES)) return 0;
    for (uint32_t p=0;p<s->pages;++p) if (changed(s,p))
        if (!pst_w_u32(&w,p) || !pst_w_bytes(&w,page(s,p),PAGE_BYTES)) return 0;
    return w.written==size;
}
int zn2_image_state_stage(Zn2ImageState *s,const uint8_t *in,uint32_t size) {
    PstR r;uint32_t magic,version,pages,count,last=0;
    if (!s) return 0;
    s->staged=NULL;s->staged_count=0;
    if (!s->known || !in || size<HEADER_BYTES || (size-HEADER_BYTES)%RECORD_BYTES) return 0;
    pst_r_init(&r,in,size);
    if (!pst_r_u32(&r,&magic) || magic!=0x31474d49u || !pst_r_u32(&r,&version) || version!=1 ||
        !pst_r_u32(&r,&pages) || pages!=s->pages || !pst_r_u32(&r,&count) ||
        count!=(size-HEADER_BYTES)/RECORD_BYTES || count>pages) return 0;
    for (uint32_t i=0;i<count;++i) {
        uint32_t index;
        if (!pst_r_u32(&r,&index) || index>=pages || (i && index<=last)) return 0;
        last=index;r.p+=PAGE_BYTES;
    }
    /* Only after the complete record list passes: cache original pages for
     * restore. This changes no live image bytes and performs no allocation. */
    for (uint32_t i=0;i<count;++i) {
        remember(s,index_at(in+HEADER_BYTES+i*RECORD_BYTES));
    }
    s->staged=in+HEADER_BYTES;s->staged_count=count;return 1;
}
int zn2_image_state_commit(Zn2ImageState *s) {
    if (!s || !s->staged) return 0;
    for (uint32_t p=0;p<s->pages;++p) if (s->known[p])
        memcpy(page(s,p),s->original+p*PAGE_BYTES,PAGE_BYTES);
    const uint8_t *next=s->staged;
    for (uint32_t i=0;i<s->staged_count;++i) {
        const uint32_t index=index_at(next);
        memcpy(page(s,index),next+4,PAGE_BYTES);next+=RECORD_BYTES;
    }
    s->staged=NULL;s->staged_count=0;return 1;
}
