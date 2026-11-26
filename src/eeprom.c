/* SPDX-License-Identifier: BSD-3-Clause
 * AT28C16 byte-write behavior: Atmel doc0540, rev 0540B-10/98.
 * Reference parity: MAME at28c16.cpp, smf, BSD-3-Clause, revision
 * 182207084d1e54dad27d7e67df251f68b90195b3. The board does not expose
 * A9/OE 12 V identification/erase operations. No such mode is synthesized.
 */
#include "zn2/eeprom.h"
#include <string.h>

void zn2_eeprom_init(Zn2Eeprom *chip) {
    memset(chip, 0, sizeof *chip);
    memset(chip->bytes, 0xff, sizeof chip->bytes);
    chip->deadline = UINT64_MAX;
}
void zn2_eeprom_reset(Zn2Eeprom *chip) {
    chip->now = 0;
    chip->deadline = UINT64_MAX;
    chip->busy = 0;
}
int zn2_eeprom_advance(Zn2Eeprom *chip, uint64_t ticks) {
    if (ticks < chip->now) return 0;
    chip->now = ticks;
    if (chip->busy && ticks >= chip->deadline) {
        chip->busy = 0;
        chip->deadline = UINT64_MAX;
    }
    return 1;
}
int zn2_eeprom_read(Zn2Eeprom *chip, unsigned address, uint64_t ticks, uint8_t *value) {
    if (address >= ZN2_EEPROM_BYTES || !value || !zn2_eeprom_advance(chip, ticks)) return 0;
    /* DQ7 is complemented while programming; other data bits are undefined
     * in hardware. Use the pinned reference's stable lower seven bits. */
    *value = chip->busy ? (uint8_t)(chip->last_write ^ 0x80u) : chip->bytes[address];
    return 1;
}
int zn2_eeprom_write(Zn2Eeprom *chip, unsigned address, uint8_t value, uint64_t ticks) {
    if (address >= ZN2_EEPROM_BYTES || ticks > UINT64_MAX - ZN2_EEPROM_WRITE_TICKS ||
        !zn2_eeprom_advance(chip, ticks)) return 0;
    if (chip->busy || chip->bytes[address] == value) return 1;
    chip->bytes[address] = value;
    chip->last_write = value;
    chip->busy = chip->dirty = 1;
    chip->deadline = ticks + ZN2_EEPROM_WRITE_TICKS;
    return 1;
}
