#include "psx_sio_wire.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); exit(1); } } while (0)
typedef struct Pins {
    unsigned bit, edges, clock, txd, tx_value;
    uint8_t reply;
    int rxd;
} Pins;
static void clock_pin(void *ctx, int line, uint64_t tick) {
    Pins *p = (Pins *)ctx;
    (void)tick;
    CHECK(p->clock != (unsigned)line);
    p->clock = (unsigned)line;
    ++p->edges;
    if (!line) p->rxd = (p->reply >> (p->bit & 7u)) & 1u;
    else { p->tx_value |= p->txd << (p->bit & 7u); ++p->bit; }
}
static void txd_pin(void *ctx, int line, uint64_t tick) {
    Pins *p = (Pins *)ctx;
    (void)tick;
    CHECK(!p->clock);
    p->txd = (unsigned)line;
}
static int rxd_pin(void *ctx) { return ((Pins *)ctx)->rxd; }
static uint32_t read_reg(PsxSioWire *s, unsigned offset, unsigned width) {
    uint32_t v = 0;
    CHECK(psx_sio_wire_read(s, offset, width, &v)); return v;
}
static void write_reg(PsxSioWire *s, const PsxSioWirePins *pins,
                       unsigned offset, unsigned width, uint32_t v) {
    CHECK(psx_sio_wire_write(s, offset, width, v, pins));
}
static void byte(PsxSioWire *s, const PsxSioWirePins *pins, uint8_t data) {
    unsigned i;
    write_reg(s, pins, 0, 1, data);
    for (i = 0; i < 8; ++i) {
        CHECK(s->deadline != UINT64_MAX);
        CHECK(psx_sio_wire_tick(s, s->deadline, pins));
    }
}
int main(void) {
    PsxSioWire s;
    Pins p = {0, 0, 1, 1, 0, 0xa6, 1};
    PsxSioWirePins pins = {&p, clock_pin, txd_pin, rxd_pin};
    unsigned i;
    psx_sio_wire_init(&s, 100000000u, 33868800u);
    CHECK(read_reg(&s, 4, 2) == 5);
    write_reg(&s, &pins, 8, 4, (3u << 16) | 0x0du);
    write_reg(&s, &pins, 14, 2, 136);
    write_reg(&s, &pins, 0, 1, 0x5a);
    CHECK(!(read_reg(&s, 4, 2) & 7u));
    CHECK(s.deadline == (UINT64_C(100000000) * 136 + 33868799u) / 33868800u);
    CHECK(psx_sio_wire_tick(&s, s.deadline, &pins));
    CHECK((read_reg(&s, 4, 2) & 7u) == 1u);
    for (i = 1; i < 8; ++i) CHECK(psx_sio_wire_tick(&s, s.deadline, &pins));
    CHECK(s.now == (UINT64_C(100000000) * 136 * 8 + 33868799u) / 33868800u);
    CHECK(p.edges == 16 && p.tx_value == 0x5a);
    CHECK((read_reg(&s, 4, 2) & 7u) == 7u);
    CHECK(read_reg(&s, 0, 1) == 0xa6 && s.rx_count == 0);
    CHECK(s.deadline == UINT64_MAX);

    /* FIFO previews and 16/32-bit dequeue rules, including full-FIFO overwrite. */
    for (i = 0; i < 10; ++i) { p.reply = (uint8_t)i; byte(&s, &pins, 0); }
    CHECK(s.rx_count == 8 && !(read_reg(&s, 4, 2) & 0x10u));
    CHECK(read_reg(&s, 0, 4) == 0x03020100u && s.rx_count == 4);
    CHECK(read_reg(&s, 0, 2) == 0x0504u && s.rx_count == 3);
    CHECK(read_reg(&s, 0, 1) == 5);
    CHECK(read_reg(&s, 0, 1) == 6);
    CHECK(read_reg(&s, 0, 1) == 9);

    /* Acknowledge retriggers while the enabled receive condition remains true. */
    write_reg(&s, &pins, 10, 2, 0x0803u);
    p.reply = 0x5c; byte(&s, &pins, 0xff);
    CHECK(s.irq && s.irq_edges == 1);
    write_reg(&s, &pins, 10, 2, 0x0813u);
    CHECK(s.irq && s.irq_edges == 2);
    (void)read_reg(&s, 0, 1);
    write_reg(&s, &pins, 10, 2, 0x0813u);
    CHECK(!s.irq && s.irq_edges == 2);
    write_reg(&s, &pins, 10, 2, 0x1003u);
    psx_sio_wire_dsr(&s, 0);
    CHECK((read_reg(&s, 4, 2) & 0x280u) == 0x280u && s.irq_edges == 3);
    psx_sio_wire_dsr(&s, 1);
    write_reg(&s, &pins, 10, 2, 0x1013u);
    CHECK(!(read_reg(&s, 4, 2) & 0x280u));

    /* RX force is one byte, independent of chip select. */
    write_reg(&s, &pins, 10, 2, 5);
    byte(&s, &pins, 0xff);
    CHECK(s.rx_count == 1 && !(s.control & 4u));
    (void)read_reg(&s, 0, 1);
    byte(&s, &pins, 0xff);
    CHECK(s.rx_count == 0);
    CHECK(!psx_sio_wire_write(&s, 1, 4, 0, &pins));
    write_reg(&s, &pins, 8, 2, 0x011du);
    write_reg(&s, &pins, 0, 1, 0);
    CHECK(!psx_sio_wire_tick(&s, s.deadline, &pins));
    puts("SIO0 pin order, rational bit deadlines, FIFO widths/overflow, IRQ and RX gating passed");
    return 0;
}
