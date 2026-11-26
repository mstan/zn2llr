#include "psx_board.h"
#include "psx_memory.h"
#include "crc32.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); exit(1); } } while (0)

uint32_t g_psx_ram_size = 0x400000u, g_psx_ram_mask = 0x3fffffu;
static uint8_t ram[0x400000];
static uint8_t banks[2][4] = {{1,2,3,4},{5,6,7,8}};
static uint8_t tail[4] = {9,10,11,12};
static unsigned bank, reads, generation;
uint8_t *memory_get_ram_ptr(void) { return ram; }
uint32_t overlay_watch_pagegen_sum(uint32_t p, uint32_t n) { (void)p; (void)n; return generation; }
void overlay_watch_set_range(uint32_t p, uint32_t n) { (void)p; (void)n; }
extern int psx_overlay_static_code_matches(const uint32_t *, uint32_t, uint32_t);
static PsxBoardBusResult read_bus(void *p, uint32_t a, unsigned w, uint32_t *v, uint64_t t) {
    (void)p; (void)a; (void)w; (void)v; (void)t; ++reads; return PSX_BOARD_UNHANDLED;
}
static uint8_t *image_bank(void *p, uint32_t a, size_t *n) {
    (void)p; const uint32_t off = a - 0x1fb80000u; *n = 4u - off; return banks[bank] + off;
}
static uint8_t *image_tail(void *p, uint32_t a, size_t *n) {
    (void)p; const uint32_t off = a - 0x1fb80004u; *n = 4u - off; return tail + off;
}
static const PsxBoardBusRegion regions[] = {
    {0x1fb80000u, 0x1fb80004u, 7, 0, read_bus, 0, image_bank},
    {0x1fb80004u, 0x1fb80008u, 7, 0, read_bus, 0, image_tail},
};
const PsxBoardDescriptor psx_board_external = {
    PSX_BOARD_ID, 1, "Synthetic ROM board", "Test only", regions, 2,
    0, 0, 0, 0, 0, 0, 0, 0
};
static uint32_t crc(const uint8_t *p, unsigned n) { return crc32_update(0xffffffffu,p,n)^0xffffffffu; }
int main(void) {
    const uint32_t rom[] = {0x1fb80000u,4};
    const uint32_t joined[] = {0x1fb80000u,8};
    const uint32_t mixed[] = {0x80000000u,4,0x1fb80000u,4};
    const uint32_t hole[] = {0x1fb80000u,12}, mmio[] = {0x1fa10300u,4};
    CHECK(psx_board_initialize());
    const uint32_t first = crc(banks[0],4), second = crc(banks[1],4);
    CHECK(psx_overlay_static_code_matches(rom,1,first));
    bank=1;
    CHECK(!psx_overlay_static_code_matches(rom,1,first));
    CHECK(psx_overlay_static_code_matches(rom,1,second));
    CHECK(psx_board_write_image(0xbfb80002u,0xa55au,2)==1);
    CHECK(banks[1][2]==0x5a && banks[1][3]==0xa5);
    CHECK(!psx_overlay_static_code_matches(rom,1,second));
    CHECK(psx_board_write_image(0x1fb80002u,0x0807u,2)==1);
    CHECK(psx_overlay_static_code_matches(rom,1,second));
    uint8_t before_tail[4]; memcpy(before_tail,tail,4);
    CHECK(psx_board_write_image(0x1fb80006u,0x12345678u,4)==0);
    CHECK(!memcmp(before_tail,tail,4)); /* Full-span preflight: no partial store. */
    banks[1][2] ^= 0x80;
    CHECK(!psx_overlay_static_code_matches(rom,1,second));
    banks[1][2] ^= 0x80; /* Transaction owner rolls the image bytes back. */
    CHECK(psx_overlay_static_code_matches(rom,1,second));
    uint32_t c=crc32_update(0xffffffffu,banks[1],4);
    c=crc32_update(c,tail,4)^0xffffffffu;
    CHECK(psx_overlay_static_code_matches(joined,1,c));
    CHECK(!psx_overlay_static_code_matches(hole,1,c));
    CHECK(!psx_overlay_static_code_matches(mmio,1,0));
    c=crc32_update(0xffffffffu,ram,4);
    c=crc32_update(c,banks[1],4)^0xffffffffu;
    CHECK(psx_overlay_static_code_matches(mixed,2,c));
    ram[0]=0x80; ++generation;
    CHECK(!psx_overlay_static_code_matches(mixed,2,c));
    CHECK(reads==0); /* Code guards never execute device-register reads. */
    puts("ROM bank identity, image patches/rollback, mixed ranges and aperture bounds passed");
    return 0;
}
