#include "zn2/input.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do {if(!(x)) {fprintf(stderr,"Input check failed at%d: %s\n",__LINE__,#x);exit(1);}} while(0)
int main(void) {
    uint16_t pads[2]={0xffff,0xffff};
    uint32_t ports[6];
    unsigned i,player;
    zn2_input_from_pads(ports,pads);
    for(i=0;i<6;++i) CHECK(ports[i]==UINT32_MAX);
    for(player=0;player<2;++player) {
        pads[player]=(uint16_t)~((1u<<4)|(1u<<7)|(1u<<14)|(1u<<3)|1u);
        zn2_input_from_pads(ports,pads);
        CHECK((ports[player]&255u)==0xeau); // Up, Left and button1
        CHECK(ports[player^1]==UINT32_MAX);
        CHECK((ports[3]&255u)==(255u^((1u<<player)|(1u<<(player+4)))));
        CHECK(ports[2]==UINT32_MAX && ports[4]==UINT32_MAX && ports[5]==UINT32_MAX);
        pads[player]=0xffff;
    }
    pads[0]=(uint16_t)~((1u<<1)|(1u<<2));
    zn2_input_from_pads(ports,pads);
    CHECK((ports[2]&255u)==0xfcu && ports[3]==UINT32_MAX);
    pads[0]=0xffff;
    pads[1]=(uint16_t)~((1u<<1)|(1u<<2));
    zn2_input_from_pads(ports,pads);
    CHECK(ports[2]==UINT32_MAX);
    puts("Independent player wiring, coin/start, service/test and disconnected harnesses passed");
    return 0;
}
