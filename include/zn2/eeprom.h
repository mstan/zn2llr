/* SPDX-License-Identifier: BSD-3-Clause */
#ifndef SONYZN2_EEPROM_H
#define SONYZN2_EEPROM_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define ZN2_EEPROM_BYTES 2048u
/* AT28C16 fast variant: 200 us at the 100 MHz board oscillator. */
#define ZN2_EEPROM_WRITE_TICKS UINT64_C(20000)
typedef struct Zn2Eeprom {
    uint8_t bytes[ZN2_EEPROM_BYTES];
    uint64_t now, deadline;
    uint8_t last_write, busy, dirty;
} Zn2Eeprom;

void zn2_eeprom_init(Zn2Eeprom *chip);
/* Board reset preserves nonvolatile bytes; no power-loss model is claimed. */
void zn2_eeprom_reset(Zn2Eeprom *chip);
int zn2_eeprom_advance(Zn2Eeprom *chip, uint64_t ticks);
int zn2_eeprom_read(Zn2Eeprom *chip, unsigned address, uint64_t ticks, uint8_t *value);
int zn2_eeprom_write(Zn2Eeprom *chip, unsigned address, uint8_t value, uint64_t ticks);

#ifdef __cplusplus
}
#endif
#endif
