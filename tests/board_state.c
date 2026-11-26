#ifdef NDEBUG
#undef NDEBUG
#endif
#include "board_state.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

int main(void) {
    const uint8_t key[8] = {1,2,4,8,16,32,64,128};
    Zn2BoardState original = {0}, restored = {0}, before;
    const uint32_t size = zn2_board_state_bytes();
    uint8_t *wire = malloc(size), *round_trip = malloc(size);
    uint8_t a, b;
    assert(wire && round_trip);
    zn2_cat702_init(&original.cat[0], key);
    zn2_cat702_init(&original.cat[1], key);
    zn2_mcu_init(&original.mcu);
    psx_sio_wire_init(&original.serial, (uint32_t)ZN2_MASTER_HZ, 33868800u);
    zn2_eeprom_init(&original.eeprom);
    original.spu_read_deadline = UINT64_MAX;
    original.bank = 9;
    assert(zn2_eeprom_write(&original.eeprom, 17, 0x61, 10));
    assert(zn2_board_state_save(&original, wire, size));
    assert(zn2_board_state_load(&restored, wire, size));
    assert(restored.bank == 9 && restored.eeprom.busy);
    assert(zn2_board_state_save(&restored, round_trip, size));
    assert(!memcmp(wire, round_trip, size));
    assert(zn2_eeprom_read(&original.eeprom, 17, 20010, &a));
    assert(zn2_eeprom_read(&restored.eeprom, 17, 20010, &b) && a == b && b == 0x61);
    before = restored;
    wire[0] ^= 1;
    assert(!zn2_board_state_load(&restored, wire, size));
    assert(!memcmp(&before, &restored, sizeof before));
    wire[0] ^= 1;
    assert(!zn2_board_state_load(&restored, wire, size - 1));
    assert(!memcmp(&before, &restored, sizeof before));
    restored.serial.rx_count = 9;
    assert(!zn2_board_state_save(&restored, round_trip, size));
    free(wire); free(round_trip);
    puts("Board state uses canonical fields, resumes EEPROM and rejects invalid candidates atomically");
    return 0;
}
