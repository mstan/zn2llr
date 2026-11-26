#ifdef NDEBUG
#undef NDEBUG
#endif
#include "zn2/eeprom.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    Zn2Eeprom chip, copy, before;
    uint8_t value;
    zn2_eeprom_init(&chip);
    assert(zn2_eeprom_read(&chip, 2047, 0, &value) && value == 0xff);
    assert(zn2_eeprom_write(&chip, 13, 0x35, 100));
    assert(chip.busy && chip.dirty && chip.deadline == 20100);
    assert(zn2_eeprom_read(&chip, 13, 100, &value) && value == 0xb5);
    /* A second access cannot restart programming or alter another byte. */
    assert(zn2_eeprom_write(&chip, 14, 0x12, 200));
    assert(chip.bytes[14] == 0xff && chip.deadline == 20100);
    assert(zn2_eeprom_read(&chip, 14, 20099, &value) && value == 0xb5);
    copy = chip;
    assert(zn2_eeprom_read(&chip, 13, 20100, &value) && value == 0x35);
    assert(!chip.busy && chip.deadline == UINT64_MAX);
    assert(zn2_eeprom_read(&copy, 13, 20100, &value) && value == 0x35);
    assert(memcmp(&chip, &copy, sizeof chip) == 0);
    chip.dirty = 0;
    assert(zn2_eeprom_write(&chip, 13, 0x35, 20200) && !chip.busy && !chip.dirty);
    assert(zn2_eeprom_write(&chip, 2047, 0xe1, 20201));
    assert(zn2_eeprom_read(&chip, 2047, 20202, &value) && value == 0x61);
    before = chip;
    assert(!zn2_eeprom_write(&chip, 2048, 0, 20203));
    assert(!zn2_eeprom_read(&chip, 0, 20199, &value));
    assert(memcmp(&chip, &before, sizeof chip) == 0);
    zn2_eeprom_reset(&chip);
    assert(chip.dirty && !chip.busy && chip.now == 0);
    assert(zn2_eeprom_read(&chip, 2047, 0, &value) && value == 0xe1);
    puts("EEPROM DQ7 polling, write timing, busy refusal, reset and state continuation passed");
    return 0;
}
