#ifndef ZN2_INPUT_H
#define ZN2_INPUT_H
#include <stdint.h>
/* Default three-button, two-player Capcom wiring. Host pads use the shared
 * frontend's active-low PS1 bit layout. This does not put pads on SIO0:
 * the arcade serial wire remains exclusively owned by CAT702/MCU devices.
 * Select inserts a coin, Start starts, Cross/Circle/Square are buttons1..3;
 * player1 R3 holds Test and L3 holds Service. Extra/debug harnesses stay high. */
static inline void zn2_input_from_pads(uint32_t ports[6],const uint16_t pads[2]) {
    static const unsigned bits[7]={4,6,7,5,14,13,15};
    unsigned player,button;
    for(button=0;button<6;++button) ports[button]=UINT32_MAX;
    for(player=0;player<2;++player) {
        for(button=0;button<7;++button)
            if(!(pads[player]&(1u<<bits[button]))) ports[player]&=~(1u<<button);
        if(!(pads[player]&(1u<<3))) ports[3]&=~(1u<<player);
        if(!(pads[player]&1u)) ports[3]&=~(1u<<(4+player));
    }
    if(!(pads[0]&(1u<<2))) ports[2]&=~1u;
    if(!(pads[0]&(1u<<1))) ports[2]&=~2u;
}
#endif
