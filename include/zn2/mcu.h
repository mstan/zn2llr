/* SPDX-License-Identifier: BSD-3-Clause
 * Protocol model derived from MAME's znmcu device, copyright smf.
 * No original MCU firmware is executed. See THIRD_PARTY_NOTICES.md.
 */
#ifndef SONYZN2_MCU_H
#define SONYZN2_MCU_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define ZN2_MASTER_HZ UINT64_C(100000000)
#define ZN2_MCU_NO_DEADLINE UINT64_MAX
#define ZN2_MCU_IMPLEMENTATION "zn-mcu-protocol-model-v1 (undumped firmware)"

/* Time is in 100 MHz board oscillator ticks, not MIPS instructions.
 * The board scheduler converts its CPU/device domains to this timeline.
 * All members are deterministic guest/device values; no host pointers.
 */
typedef struct Zn2Mcu {
    uint64_t now, deadline;
    uint16_t trackball_input[4], trackball_history[4];
    uint8_t analog_input[8], dips;
    uint8_t send[9];
    uint8_t clock, select, bit;
    uint32_t byte;
    uint8_t databytes, analog_mode, trackball_mode;
    uint8_t dataout, dsr, timer_phase;
} Zn2Mcu;

void zn2_mcu_init(Zn2Mcu *mcu);
/* Returns zero on a backwards timestamp, without changing the device. */
int zn2_mcu_advance(Zn2Mcu *mcu, uint64_t ticks);
int zn2_mcu_select(Zn2Mcu *mcu, int line, uint64_t ticks);
int zn2_mcu_clock(Zn2Mcu *mcu, int line, uint64_t ticks);
const char *zn2_mcu_implementation(void);

#ifdef __cplusplus
}
#endif
#endif
