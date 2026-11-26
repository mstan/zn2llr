#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include "zn2/rom_bus.h"

int main(void) {
    const size_t window = 0x400000;
    uint8_t *program = (uint8_t *)malloc(3 * window);
    uint8_t *country = (uint8_t *)malloc(0x80000);
    Zn2RomBus bus;
    Zn2RomView view;
    uint32_t value = 0;
    assert(program && country);
    memset(program, 0x11, window);
    memset(program + window, 0x22, window);
    memset(program + 2 * window, 0x33, window);
    memset(country, 0x44, 0x80000);
    assert(!zn2_rom_bus_init(&bus, program, 3 * window, country, 1));
    assert(zn2_rom_bus_init(&bus, program, 3 * window, country, 0x80000));
    assert(zn2_rom_bus_read(&bus, 0x1f000000, 4, &value) == ZN2_BUS_HANDLED && value == 0x11111111);
    assert(zn2_rom_bus_read(&bus, 0x9f400000, 2, &value) == ZN2_BUS_HANDLED && value == 0x2222);
    assert(zn2_rom_bus_view(&bus, 0xbf400004, &view) == ZN2_BUS_HANDLED);
    assert(view.region == ZN2_ROM_PROGRAM && view.physical_offset == window + 4 && view.bank == 0);
    assert(zn2_rom_bus_write(&bus, 0x1fb00000, 4, 0x31) == ZN2_BUS_HANDLED);
    assert(bus.bank == 1);
    assert(zn2_rom_bus_read(&bus, 0xbf400000, 1, &value) == ZN2_BUS_HANDLED && value == 0x33);
    assert(zn2_rom_bus_view(&bus, 0x1f400000, &view) == ZN2_BUS_HANDLED);
    assert(view.physical_offset == 2 * window && view.bank == 1);
    assert(zn2_rom_bus_read(&bus, 0x1f3ffffc, 4, &value) == ZN2_BUS_HANDLED && value == 0x11111111);
    assert(zn2_rom_bus_read(&bus, 0x1fbffffc, 4, &value) == ZN2_BUS_HANDLED && value == 0x44444444);
    assert(zn2_rom_bus_write(&bus, 0x1fb80000, 4, 0) == ZN2_BUS_HANDLED);
    assert(zn2_rom_bus_read(&bus, 0x1fb80000, 4, &value) == ZN2_BUS_HANDLED && value == 0x44444444);
    assert(zn2_rom_bus_view(&bus, 0x1fb80000, &view) == ZN2_BUS_HANDLED);
    view.bytes[0] = 0x55; /* loaded-image write capability; original file is unrelated */
    assert(zn2_rom_bus_read(&bus, 0x1fb80000, 2, &value) == ZN2_BUS_HANDLED && value == 0x4455);
    assert(zn2_rom_bus_read(&bus, 0x1fb80001, 2, &value) == ZN2_BUS_INVALID);
    assert(zn2_rom_bus_read(&bus, 0x1f000000, 3, &value) == ZN2_BUS_INVALID);
    assert(zn2_rom_bus_write(&bus, 0x1fb00000, 1, 15) == ZN2_BUS_HANDLED);
    value = 0xdeadbeef;
    assert(zn2_rom_bus_read(&bus, 0x1f400000, 4, &value) == ZN2_BUS_UNHANDLED && value == 0xdeadbeef);
    assert(zn2_rom_bus_read(&bus, 0x1fa00000, 4, &value) == ZN2_BUS_UNHANDLED && value == 0xdeadbeef);
    zn2_rom_bus_reset(&bus);
    assert(bus.bank == 0);
    free(country);
    free(program);
    return 0;
}
