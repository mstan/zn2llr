/* Synthetic protocol fixtures; no retail keys or firmware. */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "zn2/cat702.h"
#include "zn2/mcu.h"

static uint8_t cat_byte(Zn2Cat702 *chip, uint8_t input) {
    uint8_t output = 0;
    unsigned i;
    for (i = 0; i != 8; ++i) {
        zn2_cat702_datain(chip, (input >> i) & 1u);
        zn2_cat702_clock(chip, 0);
        output |= (uint8_t)(chip->dataout << i);
        zn2_cat702_clock(chip, 1);
    }
    return output;
}

static void cat_test(void) {
    const uint8_t zero_key[8] = {0};
    const uint8_t identity_key[8] = {1,2,4,8,16,32,64,128};
    Zn2Cat702 chip, copy;
    zn2_cat702_init(&chip, identity_key);
    assert(chip.dataout == 1);
    /* Deselected clocks cannot start a challenge or advance the counter. */
    cat_byte(&chip, 0);
    assert(chip.bit == 0 && chip.state == 0 && chip.dataout == 1);
    zn2_cat702_select(&chip, 0);
    /* TF2(FC)=AB, TF2(AB)=66, TF2(66)=22 from the documented fixed map;
     * input FF never applies a key-dependent transform. */
    assert(cat_byte(&chip, 0xff) == 0xab);
    assert(cat_byte(&chip, 0xff) == 0x66);
    assert(cat_byte(&chip, 0xff) == 0x22);
    zn2_cat702_select(&chip, 1);
    assert(chip.dataout == 1);
    zn2_cat702_select(&chip, 0);
    zn2_cat702_clock(&chip, 0);
    assert(chip.dataout == 1 && chip.bit == 0);
    copy = chip;
    zn2_cat702_clock(&chip, 0);
    assert(memcmp(&copy, &chip, sizeof(chip)) == 0);
    zn2_cat702_datain(&chip, 0);
    zn2_cat702_clock(&chip, 1);
    assert(chip.state == 0xab); /* synthetic bit-0 transform is identity */
    copy = chip;
    assert(cat_byte(&chip, 0x5a) == cat_byte(&copy, 0x5a));
    assert(memcmp(&copy, &chip, sizeof(chip)) == 0);
    zn2_cat702_init(&chip, zero_key);
    zn2_cat702_select(&chip, 0);
    assert(cat_byte(&chip, 0) == 1); /* first rising edge clears all state */
    assert(cat_byte(&chip, 0) == 0);
}

static void ready(Zn2Mcu *mcu) {
    assert(mcu->deadline != ZN2_MCU_NO_DEADLINE);
    assert(zn2_mcu_advance(mcu, mcu->deadline));
    assert(mcu->dsr == 0);
    assert(zn2_mcu_advance(mcu, mcu->deadline));
    assert(mcu->dsr == 1);
}

static uint8_t mcu_byte(Zn2Mcu *mcu) {
    uint8_t data = 0;
    unsigned i;
    for (i = 0; i != 8; ++i) {
        assert(zn2_mcu_clock(mcu, 0, mcu->now + 1));
        data |= (uint8_t)(mcu->dataout << i);
        assert(zn2_mcu_clock(mcu, 1, mcu->now + 1));
    }
    return data;
}

static void mcu_digital_test(void) {
    Zn2Mcu mcu, copy;
    zn2_mcu_init(&mcu);
    assert(strstr(zn2_mcu_implementation(), "undumped firmware"));
    assert(zn2_mcu_select(&mcu, 0, 100));
    assert(mcu.deadline == 5100 && mcu.dsr == 1);
    assert(zn2_mcu_advance(&mcu, 5099) && mcu.dsr == 1);
    mcu.dips = 5; /* sampled at ready time, not at select */
    assert(zn2_mcu_advance(&mcu, 5100) && mcu.dsr == 0);
    assert(zn2_mcu_advance(&mcu, 5599) && mcu.dsr == 0);
    assert(zn2_mcu_advance(&mcu, 5600) && mcu.dsr == 1);
    assert(mcu_byte(&mcu) == 0x15);
    ready(&mcu);
    assert(mcu_byte(&mcu) == 0);
    assert(mcu.deadline == ZN2_MCU_NO_DEADLINE);
    assert(mcu_byte(&mcu) == 0); /* overlong transfer: zero, no buffer access */
    copy = mcu;
    assert(!zn2_mcu_advance(&mcu, mcu.now - 1));
    assert(memcmp(&mcu, &copy, sizeof(mcu)) == 0);
    assert(zn2_mcu_select(&mcu, 1, mcu.now));
    assert(mcu.dsr == 1 && mcu.dataout == 1);
    assert(zn2_mcu_select(&mcu, 0, mcu.now));
    assert(zn2_mcu_select(&mcu, 1, mcu.now + 10));
    assert(zn2_mcu_advance(&mcu, mcu.now + 10000));
    assert(mcu.dsr == 1 && mcu.deadline == ZN2_MCU_NO_DEADLINE);
}

static void mcu_analog_test(void) {
    unsigned i;
    Zn2Mcu mcu, copy;
    zn2_mcu_init(&mcu);
    mcu.analog_mode = 1;
    mcu.trackball_mode = 1; /* analog takes precedence */
    for (i = 0; i != 8; ++i) mcu.analog_input[i] = (uint8_t)(17 * i);
    assert(zn2_mcu_select(&mcu, 0, 0));
    ready(&mcu);
    assert(mcu_byte(&mcu) == 0x8f);
    for (i = 0; i != 8; ++i) {
        ready(&mcu);
        if (i == 3) {
            /* A mid-transaction restore must resume from the same bit and
             * deadline, including its already-latched input packet. */
            assert(zn2_mcu_clock(&mcu, 0, mcu.now + 1));
            copy = mcu;
            {
                unsigned bit;
                uint8_t original = mcu.dataout, restored = copy.dataout;
                for (bit = 1; bit != 8; ++bit) {
                    assert(zn2_mcu_clock(&mcu, 1, mcu.now + 1));
                    assert(zn2_mcu_clock(&mcu, 0, mcu.now + 1));
                    original |= (uint8_t)(mcu.dataout << bit);
                    assert(zn2_mcu_clock(&copy, 1, copy.now + 1));
                    assert(zn2_mcu_clock(&copy, 0, copy.now + 1));
                    restored |= (uint8_t)(copy.dataout << bit);
                }
                assert(original == 17 * i && restored == original);
                assert(zn2_mcu_clock(&mcu, 1, mcu.now + 1));
                assert(zn2_mcu_clock(&copy, 1, copy.now + 1));
            }
            assert(memcmp(&mcu, &copy, sizeof(mcu)) == 0);
        } else {
            assert(mcu_byte(&mcu) == 17 * i);
        }
    }
    assert(mcu.deadline == ZN2_MCU_NO_DEADLINE);
}

static void mcu_trackball_test(void) {
    /* Four signed/modular 12-bit deltas, including negative movement and
     * counter wrap: 123, -1, 456, -789(hex). */
    static const uint8_t expected[6] = {0x23,0xf1,0xff,0x56,0x84,0x77};
    unsigned i;
    Zn2Mcu mcu;
    zn2_mcu_init(&mcu);
    mcu.trackball_mode = 1;
    mcu.trackball_input[0] = 0x0123;
    mcu.trackball_input[1] = 0xffff;
    mcu.trackball_input[2] = 0x0456;
    mcu.trackball_input[3] = (uint16_t)-0x0789;
    assert(zn2_mcu_select(&mcu, 0, 0));
    ready(&mcu);
    assert(mcu_byte(&mcu) == 0x6f);
    for (i = 0; i != 6; ++i) {
        ready(&mcu);
        assert(mcu_byte(&mcu) == expected[i]);
    }
    assert(zn2_mcu_select(&mcu, 1, mcu.now));
    assert(zn2_mcu_select(&mcu, 0, mcu.now));
    ready(&mcu);
    assert(mcu_byte(&mcu) == 0x6f);
    for (i = 0; i != 6; ++i) {
        ready(&mcu);
        assert(mcu_byte(&mcu) == 0); /* histories advanced at sample time */
    }
}

int main(void) {
    cat_test();
    mcu_digital_test();
    mcu_analog_test();
    mcu_trackball_test();
    return 0;
}
