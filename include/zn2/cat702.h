/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright (c) 2026 Matthew Stan
 * Protocol and transformations derived from MAME's CAT702 device (smf).
 * See THIRD_PARTY_NOTICES.md for the retained notice and source revision.
 */
#ifndef SONYZN2_CAT702_H
#define SONYZN2_CAT702_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct Zn2Cat702 {
    uint8_t transform[8][8];
    uint8_t state, bit;
    uint8_t select, clock, datain, dataout;
} Zn2Cat702;

/* key is the user-supplied eight-byte identity of this physical device. */
void zn2_cat702_init(Zn2Cat702 *chip, const uint8_t key[8]);
void zn2_cat702_select(Zn2Cat702 *chip, int line);
void zn2_cat702_datain(Zn2Cat702 *chip, int line);
void zn2_cat702_clock(Zn2Cat702 *chip, int line);

#ifdef __cplusplus
}
#endif
#endif
