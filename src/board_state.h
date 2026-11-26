#ifndef SONYZN2_BOARD_STATE_H
#define SONYZN2_BOARD_STATE_H
#include "zn2/cat702.h"
#include "zn2/mcu.h"
#include "zn2/eeprom.h"
#include "psx_sio_wire.h"

/* Device values only. Host storage paths and sound-object handles stay out. */
typedef struct Zn2BoardState {
    Zn2Cat702 cat[2];
    Zn2Mcu mcu;
    PsxSioWire serial;
    uint64_t serial_irq_seen;
    uint32_t inputs[6];
    uint8_t key[2][8];
    Zn2Eeprom eeprom;
    uint8_t security, coin, bank;
    uint8_t spu_read_ready;
    uint64_t spu_read_deadline;
} Zn2BoardState;

uint32_t zn2_board_state_bytes(void);
int zn2_board_state_save(const Zn2BoardState *, uint8_t *, uint32_t);
/* Validates the entire candidate before changing the destination. */
int zn2_board_state_load(Zn2BoardState *, const uint8_t *, uint32_t);
#endif
