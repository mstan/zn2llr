#include "psx_board_clock.h"
#include "psx_memory.h"
#include "mod_plugins.h"
#include "gpu_sw_renderer.h"
#include "gpu_vram_dirty.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); exit(1); } } while (0)

/* These tests exercise the hardware framebuffer with presentation mods off. */
int g_ws_bd_stretch_on, g_ws_bd_stretch_pct;
int psx_ws_prim_in_backdrop(void) { return 0; }

int main(void) {
    const size_t words = PSX_GPU_VRAM_WORDS;
    uint16_t *storage = (uint16_t *)calloc(words + 2, sizeof(uint16_t));
    uint16_t *vram = storage + 1;
    uint16_t pixels[4] = {1, 2, 3, 4}, back[4];
    uint32_t display[4];
    uint64_t samples[] = {1, 2, 31, 44100, 44101, 123456789, UINT64_C(1000000000000)};
    unsigned i;
    CHECK(storage);
    storage[0] = storage[words + 1] = 0x5a5a;
    sw_renderer_init(vram);
    gpu_vram_dirty_set_tracking(1);
    gpu_vram_dirty_clear();
    sw_vram_transfer_in(1023, PSX_GPU_VRAM_HEIGHT - 1, 2, 2, pixels);
    sw_vram_transfer_out(1023, PSX_GPU_VRAM_HEIGHT - 1, 2, 2, back);
    CHECK(!memcmp(pixels, back, sizeof pixels));
    CHECK(vram[words - 1] == 1 && vram[words - 1024] == 2);
    CHECK(vram[1023] == 3 && vram[0] == 4);
    CHECK(gpu_vram_dirty_row_count() == 2);
    CHECK(gpu_vram_dirty_mask()[0] & 1u);
    CHECK(gpu_vram_dirty_mask()[(PSX_GPU_VRAM_HEIGHT - 1) / 64] & (UINT64_C(1) << 63));
    sw_copy_rect(1023, PSX_GPU_VRAM_HEIGHT - 1, 20, 600, 2, 2);
    sw_vram_transfer_out(20, 600, 2, 2, back);
    CHECK(!memcmp(pixels, back, sizeof pixels));
    sw_set_draw_area(0, 0, 1023, PSX_GPU_VRAM_HEIGHT - 1);
    sw_set_color_modulation(128, 128, 128, 1);
    sw_vram_write(0, 0, 0x1234);
#if PSX_BOARD_VRAM_HEIGHT == 1024
    sw_vram_write(0, 512, 0x4321);
#endif
    /* Bit 11 selects the upper texture-page bank only on the 2 MiB GPU. */
    sw_draw_textured_rect(100, 100, 1, 1, 0, 0, 0, 0, 0x900);
#if PSX_BOARD_VRAM_HEIGHT == 1024
    CHECK(sw_vram_read(100, 100) == 0x4321);
    CHECK(sw_vram_read(0, 0) == 0x1234);
#else
    CHECK(sw_vram_read(100, 100) == 0x1234);
#endif
    sw_vram_write(10, PSX_GPU_VRAM_HEIGHT - 1, 0x7fff);
    sw_vram_write(10, 0, 0x7fff);
    CHECK(sw_render_display(display, sizeof(uint32_t), 10, PSX_GPU_VRAM_HEIGHT - 1, 1, 2) == 2);
    CHECK(display[0] == 0xffffffffu && display[1] == 0xffffffffu);
    CHECK(storage[0] == 0x5a5a && storage[words + 1] == 0x5a5a);
    free(storage);
    psx_ram_apply_size_request();
    CHECK(memory_get_ram_bytes() == PSX_BOARD_MAIN_RAM_BYTES);
    CHECK(psx_ram_map_read(0x80400000u) == (0x00400000u & (PSX_BOARD_MAIN_RAM_BYTES - 1u)));
    CHECK(psx_ram_map_read(0xa0300000u) == (0x00300000u & (PSX_BOARD_MAIN_RAM_BYTES - 1u)));
#if !PSX_BOARD_EXTERNAL
    CHECK(psx_mod_set_main_ram_8mb(1));
    psx_ram_apply_size_request();
    CHECK(memory_get_ram_bytes() == 0x00800000u);
    CHECK(psx_ram_map_read(0xa0700000u) == 0x00700000u);
    psx_ram_reset_size_request();
    psx_ram_apply_size_request();
    CHECK(memory_get_ram_bytes() == 0x00200000u);
#endif
    for (i = 0; i != sizeof samples / sizeof samples[0]; ++i) {
        uint64_t edge = psx_clock_cycle_at_sample(samples[i]);
        CHECK(psx_clock_samples_at(edge) == samples[i]);
        CHECK(psx_clock_samples_at(edge - 1) == samples[i] - 1);
        CHECK(psx_clock_spu_boundary(edge));
        CHECK(psx_clock_spu_phase(edge) == 0);
        CHECK(psx_clock_spu_cycles_to_next(edge - 1) == 1);
    }
    puts("RAM mirrors, VRAM wrap/upper texture bank/scanout/dirty rows and rational sample boundaries passed");
    return 0;
}
