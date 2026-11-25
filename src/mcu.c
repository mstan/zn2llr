/* SPDX-License-Identifier: BSD-3-Clause
 * Adapted from MAME src/mame/sony/znmcu.cpp, copyright smf.
 * Serial behavior model only: 78081g503 firmware is undumped.
 * The 50 us ready delay, 5 us DSR pulse and mode/packet wiring follow
 * the pinned reference, not verified execution of the physical MCU.
 * See THIRD_PARTY_NOTICES.md and docs/BOARD_AUDIT.md.
 */
#include "zn2/mcu.h"
#include <string.h>

#define READY_TICKS UINT64_C(5000)
#define PULSE_TICKS UINT64_C(500)

static uint64_t after(uint64_t now, uint64_t delta) {
    return now < UINT64_MAX - delta ? now + delta : ZN2_MCU_NO_DEADLINE;
}

const char *zn2_mcu_implementation(void) { return ZN2_MCU_IMPLEMENTATION; }

void zn2_mcu_init(Zn2Mcu *mcu) {
    memset(mcu, 0, sizeof(*mcu));
    memset(mcu->analog_input, 0xff, sizeof(mcu->analog_input));
    mcu->dips = 0xff;
    mcu->clock = mcu->select = mcu->dataout = mcu->dsr = 1;
    mcu->deadline = ZN2_MCU_NO_DEADLINE;
}

static void sample_inputs(Zn2Mcu *mcu) {
    unsigned i;
    mcu->databytes = mcu->analog_mode ? 8 : mcu->trackball_mode ? 6 : 1;
    mcu->send[0] = (uint8_t)((mcu->databytes << 4) | (mcu->dips & 15u));
    if (mcu->analog_mode) {
        memcpy(mcu->send + 1, mcu->analog_input, 8);
    } else if (mcu->trackball_mode) {
        uint16_t delta[4];
        for (i = 0; i != 4; ++i) {
            delta[i] = (uint16_t)(mcu->trackball_input[i] - mcu->trackball_history[i]);
            mcu->trackball_history[i] = mcu->trackball_input[i];
        }
        for (i = 0; i != 2; ++i) {
            mcu->send[1 + 3*i] = (uint8_t)delta[2*i];
            mcu->send[2 + 3*i] = (uint8_t)(((delta[2*i] >> 8) & 15u)
                                          | ((delta[2*i+1] >> 4) & 0xf0u));
            mcu->send[3 + 3*i] = (uint8_t)delta[2*i+1];
        }
    }
}

int zn2_mcu_advance(Zn2Mcu *mcu, uint64_t ticks) {
    if (ticks < mcu->now) return 0;
    while (mcu->deadline != ZN2_MCU_NO_DEADLINE && mcu->deadline <= ticks) {
        const uint64_t event_time = mcu->deadline;
        mcu->dsr = mcu->timer_phase;
        if (mcu->timer_phase == 0) {
            if (mcu->byte == 0) sample_inputs(mcu);
            mcu->timer_phase = 1;
            mcu->deadline = after(event_time, PULSE_TICKS);
        } else {
            mcu->deadline = ZN2_MCU_NO_DEADLINE;
        }
    }
    mcu->now = ticks;
    return 1;
}

int zn2_mcu_select(Zn2Mcu *mcu, int line, uint64_t ticks) {
    const uint8_t next = line != 0;
    if (!zn2_mcu_advance(mcu, ticks)) return 0;
    if (mcu->select == next) return 1;
    if (!next) {
        mcu->bit = 0;
        mcu->byte = 0;
        mcu->timer_phase = 0;
        mcu->deadline = after(ticks, READY_TICKS);
    } else {
        mcu->dataout = mcu->dsr = 1;
        mcu->deadline = ZN2_MCU_NO_DEADLINE;
    }
    mcu->select = next;
    return 1;
}

int zn2_mcu_clock(Zn2Mcu *mcu, int line, uint64_t ticks) {
    const uint8_t next = line != 0;
    if (!zn2_mcu_advance(mcu, ticks)) return 0;
    if (mcu->clock != next && !next && !mcu->select) {
        uint8_t data = 0;
        if (mcu->byte <= mcu->databytes && mcu->byte < sizeof(mcu->send))
            data = mcu->send[mcu->byte];
        mcu->dataout = (data >> mcu->bit) & 1u;
        if (++mcu->bit == 8) {
            if (mcu->byte < mcu->databytes) {
                mcu->timer_phase = 0;
                mcu->deadline = after(ticks, READY_TICKS);
            }
            mcu->bit = 0;
            /* Excess clocks keep shifting zero; avoid a host counter wrap
             * turning an overlong transfer into another first packet. */
            if (mcu->byte != UINT32_MAX) ++mcu->byte;
        }
    }
    mcu->clock = next;
    return 1;
}
