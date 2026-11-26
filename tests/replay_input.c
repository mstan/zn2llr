#ifdef NDEBUG
#undef NDEBUG
#endif
#include "replay_input_scope.h"
#include "sio.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static uint16_t buttons[2]={0xffff,0xffff};
uint16_t sio_get_pad_buttons_slot(int slot) {return buttons[slot];}
int main(void) {
    uint64_t profile=0,changed=0;char why[128]={0};
    assert(replay_sio_input_contract(&profile,why,sizeof why));
    buttons[0]=0x7fffu;
    assert(replay_sio_input_contract(&changed,why,sizeof why) && profile==changed);
    buttons[1]=0x7fffu;
    assert(!replay_sio_input_contract(&changed,why,sizeof why));
    assert(strstr(why,"Player 2"));
    buttons[1]=0xffffu;
    assert(replay_sio_input_contract(&changed,why,sizeof why) && profile==changed);
    puts("Arcade P1 replay observes digital latches; unsupported P2 input is explicit");
    return 0;
}
