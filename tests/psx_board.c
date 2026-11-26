#include "psx_board.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); exit(1); } } while (0)

static uint8_t bytes[32];
static uint64_t observed_time;
static int flush_result = 1;
static int bind_directory(const char *directory) {
    return directory && !strcmp(directory, "test-owned-saves");
}
static int flush_saves(void) { return flush_result; }
static PsxBoardBusResult read_bus(void *p, uint32_t a, unsigned w, uint32_t *v, uint64_t t) {
    CHECK(p == bytes); observed_time = t; *v = 0x80000000u | a | w;
    return PSX_BOARD_HANDLED;
}
static PsxBoardBusResult write_bus(void *p, uint32_t a, unsigned w, uint32_t v, uint64_t t) {
    CHECK(p == bytes); observed_time = t; bytes[a - 0x1fa00000u] = (uint8_t)(v + w);
    return PSX_BOARD_HANDLED;
}
static uint8_t *image(void *p, uint32_t a, size_t *n) {
    CHECK(p == bytes); *n = sizeof bytes; return bytes + a - 0x1fa00000u;
}
static const PsxBoardBusRegion regions[] = {
    {0x1fa00000u, 0x1fa00008u, 7, bytes, read_bus, write_bus, image},
    {0x1fa00100u, 0x1fa00102u, 1, bytes, read_bus, 0, 0},
};
const PsxBoardDescriptor psx_board_external = {
    PSX_BOARD_ID, 1, "Synthetic board", "Test only", regions, 2,
    0, 0, 0, 0, 0, 0, 0, 0, 0, bind_directory, flush_saves
};
int main(void) {
    uint32_t value;
    size_t n;
    PsxBoardDescriptor bad = psx_board_external;
    PsxBoardBusRegion overlap[2] = {regions[0], regions[0]};
    CHECK(psx_board_initialize());
    CHECK(psx_board_bind_save_directory("test-owned-saves"));
    CHECK(!psx_board_bind_save_directory("wrong-directory"));
    CHECK(psx_board_flush_saves());
    flush_result = 0; CHECK(!psx_board_flush_saves());
    CHECK(!psx_board_validate(&psx_board_external));
    bad.regions = overlap; CHECK(psx_board_validate(&bad));
    bad = psx_board_external; bad.state_bytes = 1; CHECK(psx_board_validate(&bad));
    CHECK(!psx_board_claims(0x1fa00008u));
    CHECK(psx_board_read(0x1fa00008u, 1, &value, 10) == PSX_BOARD_UNHANDLED);
    CHECK(psx_board_read(0x1fa00001u, 4, &value, 10) == PSX_BOARD_INVALID);
    CHECK(psx_board_read(0x1fa00100u, 2, &value, 10) == PSX_BOARD_INVALID);
    CHECK(psx_board_write(0x1fa00100u, 1, 0, 10) == PSX_BOARD_INVALID);
    CHECK(psx_board_read(0x1fa00004u, 4, &value, 123) == PSX_BOARD_HANDLED);
    CHECK(observed_time == 123 && value == (0x80000000u | 0x1fa00004u | 4u));
    CHECK(psx_board_write(0x1fa00002u, 2, 0x71, 124) == PSX_BOARD_HANDLED);
    CHECK(observed_time == 124 && bytes[2] == 0x73);
    CHECK(psx_board_image(0x1fa00004u, &n) == bytes + 4 && n == 4);
    CHECK(psx_board_next_event() == UINT64_MAX);
    CHECK(psx_board_save(0, 0) && psx_board_load(0, 0));
    CHECK(!psx_board_save(bytes, 1));
    puts("Board aperture ownership, widths, overlap rejection and image bounds passed");
    return 0;
}
