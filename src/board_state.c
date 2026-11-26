#include "board_state.h"
#include "pst_wire.h"
#include <string.h>

static int transfer(PstW *w, PstR *r, Zn2BoardState *s) {
    unsigned i;
#define POD(x, e) do { if (!(w ? pst_w_pod(w, &(x), sizeof(x), (e)) : \
                                 pst_r_pod(r, &(x), sizeof(x), (e)))) return 0; } while (0)
#define ONE(x) POD(s->x, sizeof(s->x))
#define BYTES(x) POD(s->x, 1)
#define ARRAY(x) POD(s->x, sizeof(s->x[0]))
    for (i = 0; i < 2; ++i) {
        BYTES(cat[i].transform);
        ONE(cat[i].state); ONE(cat[i].bit);
        ONE(cat[i].select); ONE(cat[i].clock); ONE(cat[i].datain); ONE(cat[i].dataout);
    }
    ONE(mcu.now); ONE(mcu.deadline);
    ARRAY(mcu.trackball_input); ARRAY(mcu.trackball_history);
    BYTES(mcu.analog_input); ONE(mcu.dips); BYTES(mcu.send);
    ONE(mcu.clock); ONE(mcu.select); ONE(mcu.bit); ONE(mcu.byte);
    ONE(mcu.databytes); ONE(mcu.analog_mode); ONE(mcu.trackball_mode);
    ONE(mcu.dataout); ONE(mcu.dsr); ONE(mcu.timer_phase);
    ONE(serial.now); ONE(serial.deadline); ONE(serial.phase_floor); ONE(serial.irq_edges);
    ONE(serial.timeline_hz); ONE(serial.source_hz); ONE(serial.phase_remainder);
    ONE(serial.mode); ONE(serial.control); ONE(serial.baud);
    ONE(serial.holding); ONE(serial.holding_full); ONE(serial.latched_tx_enable);
    ONE(serial.tx_shift); ONE(serial.rx_shift); ONE(serial.bits_left); ONE(serial.rx_count);
    BYTES(serial.fifo); ONE(serial.dsr_level); ONE(serial.irq);
    ONE(serial_irq_seen); ARRAY(inputs); BYTES(key);
    BYTES(eeprom.bytes); ONE(eeprom.now); ONE(eeprom.deadline);
    ONE(eeprom.last_write); ONE(eeprom.busy); ONE(eeprom.dirty);
    ONE(security); ONE(coin); ONE(bank);
    ONE(spu_read_ready); ONE(spu_read_deadline);
#undef ARRAY
#undef BYTES
#undef ONE
#undef POD
    return 1;
}
static int valid(const Zn2BoardState *s) {
    unsigned i;
    for (i = 0; i < 2; ++i) {
        const Zn2Cat702 *c = s->cat + i;
        if (c->bit >= 8 || c->select > 1 || c->clock > 1 || c->datain > 1 || c->dataout > 1)
            return 0;
    }
    if (s->bank > 15 || s->spu_read_ready > 1 ||
        s->mcu.clock > 1 || s->mcu.select > 1 || s->mcu.bit > 7 ||
        s->mcu.databytes > 8 || s->mcu.analog_mode > 1 || s->mcu.trackball_mode > 1 ||
        s->mcu.dataout > 1 || s->mcu.dsr > 1 || s->mcu.timer_phase > 2 ||
        s->serial.bits_left > 8 || s->serial.rx_count > 8 ||
        s->serial.holding_full > 1 || s->serial.latched_tx_enable > 1 ||
        s->serial.dsr_level > 1 || s->serial.irq > 1 ||
        s->serial.timeline_hz != ZN2_MASTER_HZ || s->serial.source_hz != 33868800u ||
        s->serial.phase_remainder >= s->serial.source_hz ||
        s->serial_irq_seen > s->serial.irq_edges ||
        s->eeprom.busy > 1 || s->eeprom.dirty > 1 ||
        (!s->eeprom.busy && s->eeprom.deadline != UINT64_MAX)) return 0;
    if ((s->mcu.deadline != UINT64_MAX && s->mcu.deadline < s->mcu.now) ||
        (s->serial.deadline != UINT64_MAX && s->serial.deadline < s->serial.now) ||
        (s->eeprom.busy && s->eeprom.deadline <= s->eeprom.now) ||
        (s->spu_read_deadline != UINT64_MAX && s->spu_read_deadline < s->mcu.now)) return 0;
    return 1;
}
uint32_t zn2_board_state_bytes(void) {
    Zn2BoardState probe = {0};
    PstW w;
    pst_w_init(&w, 0, 0);
    pst_w_u32(&w, 0x3144325au); /* Z2D1 */
    transfer(&w, 0, &probe);
    return (uint32_t)w.written;
}
int zn2_board_state_save(const Zn2BoardState *s, uint8_t *out, uint32_t size) {
    Zn2BoardState copy;
    PstW w;
    if (!s || !out || size != zn2_board_state_bytes() || !valid(s)) return 0;
    copy = *s;
    pst_w_init(&w, out, size);
    return pst_w_u32(&w, 0x3144325au) && transfer(&w, 0, &copy) && w.written == size;
}
int zn2_board_state_load(Zn2BoardState *s, const uint8_t *in, uint32_t size) {
    Zn2BoardState candidate = {0};
    PstR r;
    uint32_t magic;
    if (!s || !in || size != zn2_board_state_bytes()) return 0;
    pst_r_init(&r, in, size);
    if (!pst_r_u32(&r, &magic) || magic != 0x3144325au ||
        !transfer(0, &r, &candidate) || r.p != r.end || !valid(&candidate)) return 0;
    *s = candidate;
    return 1;
}
