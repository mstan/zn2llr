/* SPDX-License-Identifier: BSD-3-Clause
 * Adapted from MAME src/devices/machine/cat702.cpp, copyright smf.
 * See THIRD_PARTY_NOTICES.md.
 */
#include "zn2/cat702.h"
#include <string.h>

static uint8_t substitute(uint8_t value, const uint8_t coefficients[8]) {
    uint8_t result = 0;
    unsigned i;
    for (i = 0; i != 8; ++i)
        if (value & (1u << i)) result ^= coefficients[i];
    return result;
}

static uint8_t shift_coefficient(uint8_t v) {
    return (uint8_t)((v << 1) | (((v >> 7) ^ (v >> 6)) & 1u));
}

void zn2_cat702_init(Zn2Cat702 *chip, const uint8_t key[8]) {
    unsigned row, bit;
    memset(chip, 0, sizeof(*chip));
    memcpy(chip->transform[0], key, 8);
    for (row = 1; row != 8; ++row) {
        for (bit = 0; bit != 8; ++bit) {
            uint8_t value = shift_coefficient(chip->transform[row - 1][(bit - 1) & 7u]);
            if (bit == 7) value ^= chip->transform[row][0];
            chip->transform[row][bit] = value;
        }
    }
    chip->select = chip->clock = chip->datain = chip->dataout = 1;
}

void zn2_cat702_select(Zn2Cat702 *chip, int line) {
    const uint8_t next = line != 0;
    if (next == chip->select) return;
    if (!next) {
        chip->state = 0xfc;
        chip->bit = 0;
    } else {
        chip->dataout = 1;
    }
    chip->select = next;
}

void zn2_cat702_datain(Zn2Cat702 *chip, int line) {
    chip->datain = line != 0;
}

void zn2_cat702_clock(Zn2Cat702 *chip, int line) {
    static const uint8_t start[8] = {0xff, 0xfe, 0xfc, 0xf8, 0xf0, 0xe0, 0xc0, 0x7f};
    const uint8_t next = line != 0;
    if (!chip->select) {
        if (!next && chip->clock) {
            if (chip->bit == 0) chip->state = substitute(chip->state, start);
            chip->dataout = (chip->state >> chip->bit) & 1u;
        } else if (next && !chip->clock) {
            if (!chip->datain)
                chip->state = substitute(chip->state, chip->transform[chip->bit]);
            chip->bit = (chip->bit + 1) & 7u;
        }
    }
    chip->clock = next;
}
