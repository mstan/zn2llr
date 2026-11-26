#ifndef SONYZN2_ROM_BUS_H
#define SONYZN2_ROM_BUS_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef enum Zn2BusResult {
    ZN2_BUS_UNHANDLED = 0,
    ZN2_BUS_HANDLED = 1,
    ZN2_BUS_INVALID = -1
} Zn2BusResult;

typedef enum Zn2RomRegion { ZN2_ROM_PROGRAM, ZN2_ROM_COUNTRY } Zn2RomRegion;

typedef struct Zn2RomBus {
    /* Caller-owned loaded images. Original disk inputs are never written.
     * Mutable backing is intentional: framework mod transactions can guard
     * and patch loaded bytes without changing physical cartridge wiring. */
    uint8_t *program, *country;
    size_t program_size, country_size;
    uint8_t bank;
} Zn2RomBus;

typedef struct Zn2RomView {
    uint8_t *bytes;
    size_t contiguous_bytes;
    size_t physical_offset;
    Zn2RomRegion region;
    uint8_t bank;
} Zn2RomView;

int zn2_rom_bus_init(Zn2RomBus *bus, uint8_t *program, size_t program_size,
                    uint8_t *country, size_t country_size);
void zn2_rom_bus_reset(Zn2RomBus *bus);
/* Resolve bytes and their physical identity. Instruction catalogs must guard
 * this physical identity/content as well as the guest PC after a bank change. */
Zn2BusResult zn2_rom_bus_view(Zn2RomBus *bus, uint32_t address, Zn2RomView *view);
Zn2BusResult zn2_rom_bus_read(Zn2RomBus *bus, uint32_t address, unsigned width,
                             uint32_t *value);
Zn2BusResult zn2_rom_bus_write(Zn2RomBus *bus, uint32_t address, unsigned width,
                              uint32_t value);

#ifdef __cplusplus
}
#endif
#endif
