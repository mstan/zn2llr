#include "zn2/rom_bus.h"

#define WINDOW_BYTES UINT32_C(0x400000)
#define COUNTRY_BYTES UINT32_C(0x80000)

int zn2_rom_bus_init(Zn2RomBus *bus, uint8_t *program, size_t program_size,
                    uint8_t *country, size_t country_size) {
    if (!bus || !program || !country || program_size < WINDOW_BYTES ||
        program_size % WINDOW_BYTES || program_size > (size_t)17 * WINDOW_BYTES ||
        country_size != COUNTRY_BYTES) return 0;
    bus->program = program;
    bus->program_size = program_size;
    bus->country = country;
    bus->country_size = country_size;
    bus->bank = 0;
    return 1;
}

void zn2_rom_bus_reset(Zn2RomBus *bus) { bus->bank = 0; }

Zn2BusResult zn2_rom_bus_view(Zn2RomBus *bus, uint32_t address, Zn2RomView *view) {
    const uint32_t phys = address & UINT32_C(0x1fffffff);
    Zn2RomView result;
    size_t offset, remaining;
    if (!bus || !view) return ZN2_BUS_INVALID;
    if (phys >= UINT32_C(0x1f000000) && phys < UINT32_C(0x1f800000)) {
        const int banked = phys >= UINT32_C(0x1f400000);
        const size_t in_window = (phys - UINT32_C(0x1f000000)) & (WINDOW_BYTES - 1u);
        offset = in_window + (banked ? ((size_t)bus->bank + 1) * WINDOW_BYTES : 0);
        if (offset >= bus->program_size) return ZN2_BUS_UNHANDLED;
        remaining = bus->program_size - offset;
        result.bytes = bus->program + offset;
        result.contiguous_bytes = WINDOW_BYTES - in_window;
        if (remaining < result.contiguous_bytes) result.contiguous_bytes = remaining;
        result.physical_offset = offset;
        result.region = ZN2_ROM_PROGRAM;
        result.bank = banked ? bus->bank : 0;
    } else if (phys >= UINT32_C(0x1fb80000) && phys < UINT32_C(0x1fc00000)) {
        offset = phys - UINT32_C(0x1fb80000);
        result.bytes = bus->country + offset;
        result.contiguous_bytes = bus->country_size - offset;
        result.physical_offset = offset;
        result.region = ZN2_ROM_COUNTRY;
        result.bank = 0;
    } else {
        return ZN2_BUS_UNHANDLED;
    }
    *view = result;
    return ZN2_BUS_HANDLED;
}

static int valid_width(uint32_t address, unsigned width) {
    return (width == 1 || width == 2 || width == 4) && (address & (width - 1u)) == 0;
}

Zn2BusResult zn2_rom_bus_read(Zn2RomBus *bus, uint32_t address, unsigned width,
                             uint32_t *value) {
    Zn2RomView view;
    Zn2BusResult result;
    uint32_t data = 0;
    unsigned i;
    if (!value || !valid_width(address, width)) return ZN2_BUS_INVALID;
    result = zn2_rom_bus_view(bus, address, &view);
    if (result != ZN2_BUS_HANDLED) return result;
    if (width > view.contiguous_bytes) return ZN2_BUS_INVALID;
    for (i = 0; i != width; ++i) data |= (uint32_t)view.bytes[i] << (8u * i);
    *value = data;
    return ZN2_BUS_HANDLED;
}

Zn2BusResult zn2_rom_bus_write(Zn2RomBus *bus, uint32_t address, unsigned width,
                              uint32_t value) {
    Zn2RomView view;
    Zn2BusResult result;
    if (!bus || !valid_width(address, width)) return ZN2_BUS_INVALID;
    if ((address & UINT32_C(0x1fffffff)) == UINT32_C(0x1fb00000)) {
        bus->bank = value & 15u;
        return ZN2_BUS_HANDLED;
    }
    result = zn2_rom_bus_view(bus, address, &view);
    if (result != ZN2_BUS_HANDLED) return result;
    /* Guest writes do not program mask ROM. Host mod writes use the mutable
     * resolved view under the framework's guarded transaction machinery. */
    return width <= view.contiguous_bytes ? ZN2_BUS_HANDLED : ZN2_BUS_INVALID;
}
