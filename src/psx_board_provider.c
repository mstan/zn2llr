#include "psx_board.h"
#include "psx_sio_wire.h"
#include "sio.h"
#include "interrupts.h"
#include "crash_trace.h"
#include "zn2/cat702.h"
#include "zn2/mcu.h"
#include "zn2/rom_bus.h"
#include "zn2/sound.h"
#include "zn2/input.h"
#include "zn2/eeprom.h"
#include "zn2/nvram.h"
#include "zn2/inputs.h"
#include "board_state.h"
#include "image_state.h"
#include "mod_snapshot.h"
#include "pst_wire.h"
#include "psx_sha256.h"
#include "psx_scheduler.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Capcom board wiring, separate from the shared PS1 engine. The native input
 * frontend validates original archives and assembles private regions before
 * hardware initialization. ZN2_ROM_CACHE remains a development-fixture input.
 * Unsupported bus/device observations fail explicitly. */
static Zn2RomBus rom;
static uint8_t *program, *country;
static uint8_t *sound_program, *sound_samples, *sound_firmware;
static Zn2Sound *sound;
static char eeprom_file[4096];
static Zn2BoardState state;
static Zn2BoardState staged_state;
static Zn2ImageState images;
static uint8_t input_identity[32];
static int staged_state_ready;

#define BOARD_STATE_HEADER_BYTES 48u
static uint32_t snapshot_bytes(void) {
    uint32_t audio=zn2_sound_state_bytes(sound);
    uint32_t image=zn2_image_state_bytes(&images);
    return audio && image ? BOARD_STATE_HEADER_BYTES+zn2_board_state_bytes()+audio+image : 0;
}
static int snapshot_write(uint8_t *out,uint32_t size) {
    const uint32_t board=zn2_board_state_bytes(),audio=zn2_sound_state_bytes(sound);
    const uint32_t image=zn2_image_state_bytes(&images);
    Zn2BoardState copy=state;
    PstW w;
    copy.bank=rom.bank;
    if (!out || !audio || size!=BOARD_STATE_HEADER_BYTES+board+audio+image) return 0;
    pst_w_init(&w,out,size);
    if (!pst_w_u32(&w,0x3253325au) || !pst_w_u32(&w,board) || !pst_w_u32(&w,audio) || !pst_w_u32(&w,image) ||
        !pst_w_bytes(&w,input_identity,sizeof input_identity) ||
        !zn2_board_state_save(&copy,w.p,board) || !pst_w_bytes(&w,0,board) ||
        !zn2_sound_state_save(sound,w.p,audio) || !pst_w_bytes(&w,0,audio) ||
        !zn2_image_state_save(&images,w.p,image) || !pst_w_bytes(&w,0,image)) return 0;
    return w.written==size;
}
static int snapshot_validate(const uint8_t *in,uint32_t size) {
    uint32_t magic,board,audio,image;
    uint8_t identity[32];
    Zn2BoardState candidate;
    PstR r;
    staged_state_ready=0;
    if (!psx_scheduler_state_restore_allowed() || !in || size<BOARD_STATE_HEADER_BYTES) return 0;
    pst_r_init(&r,in,size);
    if (!pst_r_u32(&r,&magic) || magic!=0x3253325au ||
        !pst_r_u32(&r,&board) || !pst_r_u32(&r,&audio) || !pst_r_u32(&r,&image) ||
        board!=zn2_board_state_bytes() || !audio || audio>4u*1024u*1024u ||
        (uint64_t)BOARD_STATE_HEADER_BYTES+board+audio+image!=size ||
        !pst_r_bytes(&r,identity,sizeof identity) || memcmp(identity,input_identity,sizeof identity) ||
        !zn2_board_state_load(&candidate,r.p,board)) return 0;
    if (memcmp(candidate.key,state.key,sizeof state.key) ||
        memcmp(candidate.cat[0].transform,state.cat[0].transform,sizeof state.cat[0].transform) ||
        memcmp(candidate.cat[1].transform,state.cat[1].transform,sizeof state.cat[1].transform)) return 0;
    r.p+=board;
    if (!zn2_sound_state_stage(sound,r.p,audio) ||
        !zn2_image_state_stage(&images,r.p+audio,image)) return 0;
    staged_state=candidate;
    staged_state_ready=1;
    return 1;
}
static void snapshot_read(const uint8_t *in,uint32_t size) {
    (void)in; (void)size;
    if (!staged_state_ready || !zn2_sound_state_commit(sound) || !zn2_image_state_commit(&images))
        psx_fatal_halt("board_state_restore_without_validation");
    state=staged_state;
    rom.bank=state.bank;
    staged_state_ready=0;
}
static int snapshot_ready(void) { return sound && psx_scheduler_state_restore_allowed(); }
static const PSXModSnapshotProvider snapshot_provider={
    2,snapshot_bytes,snapshot_write,snapshot_validate,snapshot_read,snapshot_ready
};

static int flush_saves(void) {
    if (!state.eeprom.dirty) return 1;
    if (!eeprom_file[0] || !zn2_nvram_save(eeprom_file, state.eeprom.bytes, ZN2_EEPROM_BYTES))
        return 0;
    state.eeprom.dirty = 0;
    return 1;
}
static void flush_at_exit(void) {
    if (!flush_saves()) fprintf(stderr, "[board] EEPROM remains unsaved; prior file preserved\n");
}
static int bind_save_directory(const char *directory) {
    char candidate[sizeof eeprom_file];
    if (!directory || !*directory ||
        snprintf(candidate, sizeof candidate, "%s/eeprom.nv", directory) >= (int)sizeof candidate)
        return 0;
    if (!zn2_nvram_load(candidate, state.eeprom.bytes, ZN2_EEPROM_BYTES)) {
        fprintf(stderr, "[board] Existing EEPROM cannot be loaded; preserving %s\n", candidate);
        return 0;
    }
    memcpy(eeprom_file, candidate, strlen(candidate) + 1);
    return 1;
}

static uint8_t *load_region(const char *name, size_t expected, size_t *size) {
    const char *root = zn2_inputs_region_root();
    if (!root || !*root) root = getenv("ZN2_ROM_CACHE");
    char path[4096];
    FILE *f;
    long bytes;
    uint8_t *data;
    if (!root || snprintf(path, sizeof path, "%s/%s.bin", root, name) >= (int)sizeof path)
        return 0;
    f = fopen(path, "rb");
    if (!f) return 0;
    if (fseek(f, 0, SEEK_END) || (bytes = ftell(f)) <= 0 ||
        (expected ? (size_t)bytes != expected :
         ((size_t)bytes > 17u * 0x400000u || (size_t)bytes % 0x400000u)) ||
        fseek(f, 0, SEEK_SET)) { fclose(f); return 0; }
    data = (uint8_t *)malloc((size_t)bytes);
    if (!data) { fclose(f); return 0; }
    if (fread(data, 1, (size_t)bytes, f) != (size_t)bytes || fgetc(f) != EOF) {
        free(data); fclose(f); return 0;
    }
    fclose(f);
    *size = (size_t)bytes;
    return data;
}

static void destroy(void) {
    flush_at_exit();
    eeprom_file[0] = 0;
    zn2_sound_destroy(sound); sound = 0;
    free(sound_program); free(sound_samples); free(sound_firmware);
    sound_program = sound_samples = sound_firmware = 0;
    zn2_image_state_destroy(&images);
    free(program); free(country);
    program = country = 0;
    memset(&rom, 0, sizeof rom);
}
static int initialize(void) {
    static int exit_registered;
    static int snapshot_registered;
    size_t bytes, program_bytes;
    char sound_error[256];
    unsigned i;
    if (!flush_saves()) return 0;
    destroy();
    memset(&state, 0, sizeof state);
    program = load_region("bankedroms", 0, &program_bytes);
    country = load_region("countryrom", 0x80000u, &bytes);
    sound_program = load_region("audiocpu", 0x40000u, &bytes);
    sound_samples = load_region("qsound", 0x400000u, &bytes);
    sound_firmware = load_region("qsound_dsp", 0x6000u, &bytes);
    if (!program || !country || !sound_program || !sound_samples || !sound_firmware) goto fail;
    sound = zn2_sound_create(sound_program, 0x40000u, sound_firmware, 0x6000u,
                            sound_samples, 0x400000u, sound_error, sizeof sound_error);
    if (!sound) { fprintf(stderr,"[board] %s\n",sound_error); goto fail; }
    for (i = 0; i != 2; ++i) {
        uint8_t *key = load_region(i ? "cat702_2" : "cat702_1", 8, &bytes);
        if (!key) goto fail;
        memcpy(state.key[i], key, 8); free(key);
    }
    zn2_eeprom_init(&state.eeprom);
    if (!zn2_rom_bus_init(&rom, program, program_bytes, country, 0x80000u)) goto fail;
    if (!zn2_image_state_init(&images,program,(uint32_t)program_bytes,country,0x80000u)) goto fail;
    {
        psx_sha256_ctx hash;
        psx_sha256_init(&hash);
        psx_sha256_update(&hash,program,program_bytes);
        psx_sha256_update(&hash,country,0x80000u);
        psx_sha256_update(&hash,sound_program,0x40000u);
        psx_sha256_update(&hash,sound_samples,0x400000u);
        psx_sha256_update(&hash,sound_firmware,0x6000u);
        psx_sha256_update(&hash,state.key[0],8);
        psx_sha256_update(&hash,state.key[1],8);
        psx_sha256_final(&hash,input_identity);
    }
    if (!snapshot_registered) {
        if (!psx_register_system_snapshot_provider("system.sonyzn2.devices",&snapshot_provider)) goto fail;
        snapshot_registered=1;
    }
    fprintf(stderr, "[board] CAPCOM_ZN2: RAM=4 MiB VRAM=2 MiB; %s\n",
            zn2_mcu_implementation());
    if (!exit_registered) {
        if (atexit(flush_at_exit)) goto fail;
        exit_registered = 1;
    }
    fprintf(stderr, "[board] Original Z80/QSound DSP firmware enabled; EEPROM timed writes/native persistence enabled; gameplay/audio/video qualification pending\n");
    return 1;
fail:
    fprintf(stderr, "[board] Missing/incomplete verified region cache; set ZN2_ROM_CACHE\n");
    destroy(); return 0;
}
static void reset(void) {
    unsigned i;
    staged_state_ready=0;
    zn2_rom_bus_reset(&rom);
    if (!zn2_sound_reset(sound)) psx_fatal_halt(zn2_sound_error(sound));
    state.security = state.coin = state.bank = 0;
    zn2_eeprom_reset(&state.eeprom);
    for (i = 0; i != 2; ++i) zn2_cat702_init(&state.cat[i], state.key[i]);
    zn2_mcu_init(&state.mcu);
    psx_sio_wire_init(&state.serial, (uint32_t)ZN2_MASTER_HZ, 33868800u);
    state.serial_irq_seen = 0;
    state.spu_read_ready = 0;
    state.spu_read_deadline = UINT64_MAX;
    memset(state.inputs, 0xff, sizeof state.inputs);
}
static void serial_clock(void *ctx, int line, uint64_t ticks) {
    (void)ctx;
    zn2_cat702_clock(&state.cat[0], line);
    zn2_cat702_clock(&state.cat[1], line);
    if (!zn2_mcu_clock(&state.mcu, line, ticks))
        psx_fatal_halt("board_serial_time_reversal");
}
static void serial_txd(void *ctx, int line, uint64_t ticks) {
    (void)ctx; (void)ticks;
    zn2_cat702_datain(&state.cat[0], line);
    zn2_cat702_datain(&state.cat[1], line);
}
static int serial_rxd(void *ctx) {
    (void)ctx;
    return state.cat[0].dataout & state.cat[1].dataout & state.mcu.dataout;
}
static const PsxSioWirePins serial_pins = {0, serial_clock, serial_txd, serial_rxd};
static void publish_serial_irq(void) {
    if (state.serial_irq_seen != state.serial.irq_edges) {
        state.serial_irq_seen = state.serial.irq_edges;
        psx_irq_raise(IRQ_SIO0, 0);
    }
}
static void advance(uint64_t cycles) {
    /* Selected 50 MHz CPU cycle domain to the 100 MHz board timeline.
     * This ratio is not an assertion of one retired instruction per cycle. */
    const uint64_t target = cycles * 2u;
    for (;;) {
        uint64_t tick = state.mcu.deadline;
        if (state.serial.deadline < tick) tick = state.serial.deadline;
        if (state.spu_read_deadline < tick) tick = state.spu_read_deadline;
        if (state.eeprom.deadline < tick) tick = state.eeprom.deadline;
        if (tick == UINT64_MAX || tick > target) break;
        if (!zn2_eeprom_advance(&state.eeprom, tick)) psx_fatal_halt("board_eeprom_time_reversal");
        if (state.spu_read_deadline == tick) {
            state.spu_read_ready = 1;
            state.spu_read_deadline = UINT64_MAX;
        }
        if (!zn2_mcu_advance(&state.mcu, tick)) psx_fatal_halt("board_device_time_reversal");
        psx_sio_wire_dsr(&state.serial, state.mcu.dsr);
        if (state.serial.deadline == tick && !psx_sio_wire_tick(&state.serial, tick, &serial_pins))
            psx_fatal_halt("board_serial_unsupported_wire_format");
        publish_serial_irq();
    }
    if (!zn2_mcu_advance(&state.mcu, target)) psx_fatal_halt("board_device_time_reversal");
    if (!zn2_eeprom_advance(&state.eeprom, target)) psx_fatal_halt("board_eeprom_time_reversal");
    state.serial.now = target;
    psx_sio_wire_dsr(&state.serial, state.mcu.dsr);
    publish_serial_irq();
    if (!zn2_sound_advance(sound, target)) psx_fatal_halt(zn2_sound_error(sound));
}
static uint64_t next_event(void) {
    uint64_t tick = state.mcu.deadline;
    if (state.serial.deadline < tick) tick = state.serial.deadline;
    if (state.spu_read_deadline < tick) tick = state.spu_read_deadline;
    if (state.eeprom.deadline < tick) tick = state.eeprom.deadline;
    return tick == UINT64_MAX ? UINT64_MAX : (tick + 1u) / 2u;
}
static int input_port(uint32_t a) {
    static const uint32_t bases[6] = {
        0x1fa00000u, 0x1fa00100u, 0x1fa00200u, 0x1fa00300u, 0x1fa10000u, 0x1fa10100u
    };
    unsigned i;
    for (i = 0; i < 6; ++i) if ((a & ~3u) == bases[i]) return (int)i;
    return -1;
}
static PsxBoardBusResult read_bus(void *ctx, uint32_t a, unsigned w,
                                  uint32_t *v, uint64_t cycles) {
    Zn2BusResult result;
    (void)ctx;
    result = zn2_rom_bus_read(&rom, a, w, v);
    if (result != ZN2_BUS_UNHANDLED) return (PsxBoardBusResult)result;
    advance(cycles);
    if (a >= 0x1f801040u && a < 0x1f801050u)
        return psx_sio_wire_read(&state.serial, a - 0x1f801040u, w, v) ? PSX_BOARD_HANDLED : PSX_BOARD_INVALID;
    {
        int port = input_port(a);
        if (port >= 0) {
            const uint16_t pads[2] = {sio_get_pad_buttons_slot(0),sio_get_pad_buttons_slot(1)};
            zn2_input_from_pads(state.inputs,pads);
            uint32_t bits = state.inputs[port] >> ((a & 3u) * 8u);
            *v = w == 4 ? bits : bits & ((1u << (w * 8u)) - 1u);
            return PSX_BOARD_HANDLED;
        }
    }
    if (w == 1 && a == 0x1fa10200u) { *v = 0x69; return PSX_BOARD_HANDLED; }
    if (w == 1 && a == 0x1fa10300u) { *v = state.security; return PSX_BOARD_HANDLED; }
    if (w == 1 && a == 0x1fa20000u) { *v = state.coin; return PSX_BOARD_HANDLED; }
    /* Reference nopr windows; verified as zero for 8/16/32-bit reads in the
     * independent TGM reference. Physical interrupt/I/O function unknown. */
    if ((a >= 0x1fa30000u && a < 0x1fa30004u && w <= 0x1fa30004u - a) ||
        (a >= 0x1fa40000u && a < 0x1fa40004u && w <= 0x1fa40004u - a)) {
        *v = 0; return PSX_BOARD_HANDLED;
    }
    /* Unidentified, pulled-up board read aperture in the reference map.
     * This is not a security acknowledgement or an emulated device command. */
    if (a >= 0x1fb20000u && a < 0x1fb20008u && w <= 0x1fb20008u - a) {
        *v = w == 4 ? UINT32_MAX : (1u << (w * 8u)) - 1u;
        return PSX_BOARD_HANDLED;
    }
    /* INFERRED ZN-2 SPU bus-read synchronizer. Native firmware552E8
     * discards this aperture's value, polls1FA60000.3, then reads the real
     * SPU register. MAME marks the physical function unknown and toggles
     * the status on reads. Here a request completes on the next33.8688MHz
     * SPU clock edge; status polling itself cannot complete a transaction.
     * Both request/completion semantics and latency are unqualified
     * hypotheses, not accuracy acceptance; see BOARD_AUDIT.md. */
    if (a >= 0x1fa51c00u && a < 0x1fa51e00u && w <= 0x1fa51e00u - a) {
        const uint64_t tick = cycles * 2u;
        const uint64_t edge = (tick / 15625u) * 5292u +
                              ((tick % 15625u) * 5292u) / 15625u + 1u;
        state.spu_read_ready = 0;
        state.spu_read_deadline = (edge / 5292u) * 15625u +
                                 ((edge % 5292u) * 15625u + 5291u) / 5292u;
        *v = 0; return PSX_BOARD_HANDLED;
    }
    if (a == 0x1fa60000u) {
        *v = state.spu_read_ready ? 8u : 0u;
        return PSX_BOARD_HANDLED;
    }
    /* Additional player button ports; disconnected inputs are pulled high. */
    if (((a & ~3u) == 0x1fb40010u || (a & ~3u) == 0x1fb40020u)) {
        *v = w == 4 ? UINT32_MAX : (1u << (w * 8u)) - 1u;
        return PSX_BOARD_HANDLED;
    }
    if (a >= 0x1faf0000u && a < 0x1faf0800u && w == 1) {
        uint8_t byte;
        if (!zn2_eeprom_read(&state.eeprom, a - 0x1faf0000u, cycles * 2u, &byte))
            return PSX_BOARD_INVALID;
        *v = byte; return PSX_BOARD_HANDLED;
    }
    return PSX_BOARD_UNHANDLED;
}
static PsxBoardBusResult write_bus(void *ctx, uint32_t a, unsigned w,
                                   uint32_t v, uint64_t cycles) {
    Zn2BusResult result;
    (void)ctx;
    result = zn2_rom_bus_write(&rom, a, w, v);
    if (result != ZN2_BUS_UNHANDLED) { state.bank = rom.bank; return (PsxBoardBusResult)result; }
    advance(cycles);
    if (a >= 0x1f801040u && a < 0x1f801050u) {
        int ok = psx_sio_wire_write(&state.serial, a - 0x1f801040u, w, v, &serial_pins);
        publish_serial_irq();
        return ok ? PSX_BOARD_HANDLED : PSX_BOARD_INVALID;
    }
    /* These apertures are wired input ports, not writable RAM. BIOS startup
     * writes them while probing the I/O board; their input values survive.
     * MAME zn.cpp maps these exact four-byte windows as read-only ports. */
    if (input_port(a) >= 0) return PSX_BOARD_HANDLED;
    /* The BIOS pulses this four-byte aperture at BFC0610C. The pinned ZN
     * map treats it as noprw and suspects an interrupt-related purpose.
     * Follow that reference no-op provisionally; the physical function is
     * unidentified. Keep other unknown writes fail-closed. */
    if (a >= 0x1fa30000u && a < 0x1fa30004u && w <= 0x1fa30004u - a)
        return PSX_BOARD_HANDLED;
    if (w == 1 && a == 0x1fa10300u) {
        state.security = (uint8_t)v;
        zn2_cat702_select(&state.cat[0], (v >> 2) & 1);
        zn2_cat702_select(&state.cat[1], (v >> 3) & 1);
        state.mcu.analog_mode = (v >> 4) & 1;
        state.mcu.trackball_mode = (v >> 5) & 1;
        zn2_mcu_select(&state.mcu, (v & 0x8c) != 0x8c, cycles * 2u);
        psx_sio_wire_dsr(&state.serial, state.mcu.dsr);
        publish_serial_irq();
        return PSX_BOARD_HANDLED;
    }
    if (w == 1 && a == 0x1fa20000u) { state.coin = (uint8_t)v; return PSX_BOARD_HANDLED; }
    /* Observed SH4000 at8003EC98; no handler in the independent reference.
     * Ignore that exact write aperture provisionally. Its purpose is unknown. */
    if (a == 0x1fb40040u && w == 2) return PSX_BOARD_HANDLED;
    /* Low byte is the physical latch. Original firmware uses halfword stores
     * at8003ED90/3EDBC; upper byte lanes are not connected. */
    if (a == 0x1fb60000u) {
        if (!zn2_sound_command(sound, (uint8_t)v)) psx_fatal_halt(zn2_sound_error(sound));
        return PSX_BOARD_HANDLED;
    }
    if (a >= 0x1faf0000u && a < 0x1faf0800u && w == 1)
        return zn2_eeprom_write(&state.eeprom, a - 0x1faf0000u, (uint8_t)v, cycles * 2u)
            ? PSX_BOARD_HANDLED : PSX_BOARD_INVALID;
    return PSX_BOARD_UNHANDLED;
}
static uint8_t *image(void *ctx, uint32_t a, size_t *bytes) {
    Zn2RomView view;
    (void)ctx;
    if (zn2_rom_bus_view(&rom, a, &view) != ZN2_BUS_HANDLED) return 0;
    *bytes = view.contiguous_bytes; return view.bytes;
}
static int prepare_image_write(uint32_t address,unsigned width) {
    for (unsigned i=0;i<width;++i) {
        Zn2RomView view;
        if (zn2_rom_bus_view(&rom,address+i,&view)!=ZN2_BUS_HANDLED) return 0;
        const size_t offset=view.physical_offset+(view.region==ZN2_ROM_COUNTRY?rom.program_size:0);
        if (!zn2_image_state_prepare_write(&images,(uint32_t)offset,1)) return 0;
    }
    return 1;
}
static void mix_audio(int16_t *stereo, uint32_t frames) {
    if (!zn2_sound_mix(sound, stereo, frames)) psx_fatal_halt(zn2_sound_error(sound));
}
static int original_input_digest(uint8_t out[32]) {
    if (!sound || !out) return 0;
    memcpy(out,input_identity,32);return 1;
}
static const PsxBoardBusRegion regions[] = {
    {0x1f000000u, 0x1f800000u, 7, 0, read_bus, write_bus, image},
    /* SIO0 belongs to the arcade serial chain, never PS1 pads/cards. */
    {0x1f801040u, 0x1f801050u, 7, 0, read_bus, write_bus, 0},
    {0x1fa00000u, 0x1fc00000u, 7, 0, read_bus, write_bus, image},
};
const PsxBoardDescriptor psx_board_external = {
    "CAPCOM_ZN2", 1, "Capcom Sony ZN-2 COH-3002C",
    ZN2_MCU_IMPLEMENTATION "; inferred SPU bus synchronizer; bring-up, not gameplay-qualified",
    regions, sizeof regions / sizeof regions[0],
    /* Complete state belongs to the required system snapshot provider. */
    initialize, reset, destroy, advance, next_event, 0, 0, 0, mix_audio,
    bind_save_directory, flush_saves, &zn2_input_frontend, original_input_digest, prepare_image_write
};
