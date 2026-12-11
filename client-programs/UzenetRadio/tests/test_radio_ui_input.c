#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../radio_input_decode.h"
#include "../radio_text_edit.h"

int main(void)
{
    ur_pointer_packet_t p;
    ur_decode_snes_pointer(0x8300u, 0x8507u, &p);
    assert(p.present && p.left && p.right);
    assert(p.dx == 7 && p.dy == -5);
    ur_decode_snes_pointer(0u, 0xffffu, &p);
    assert(!p.present && !p.left && !p.right && p.dx == 0 && p.dy == 0);

    uint16_t standard[2]={0x0001u,0x0108u},extended[2]={0xffffu,0xffffu};
    assert(ur_decode_dual_input(standard,extended,&p)==0x0109u);
    assert(!p.present && !p.left && !p.right && !p.dx && !p.dy);
    standard[0]=0x8300u;extended[0]=0x8507u;
    assert(ur_decode_dual_input(standard,extended,&p)==0x0108u);
    assert(p.present && p.left && p.right && p.dx==7 && p.dy==-5);
    standard[0]=0x0002u;standard[1]=0x8200u;extended[1]=0x0182u;
    assert(ur_decode_dual_input(standard,extended,&p)==0x0002u);
    assert(p.present && p.left && !p.right && p.dx==-2 && p.dy==1);
    standard[0]=0x8100u;extended[0]=0x0203u;
    assert(ur_decode_dual_input(standard,extended,&p)==0u);
    assert(p.left && p.right && p.dx==1 && p.dy==3);
    extended[0]=extended[1]=0x7fffu;
    ur_decode_dual_input(standard,extended,&p);
    assert(p.dx==-127 && p.dy==127);
    standard[0]=standard[1]=0u;
    assert(!ur_decode_dual_input(standard,extended,&p) && !p.present && !p.dx && !p.dy);
    standard[0]=0xffffu;standard[1]=0x9000u;
    assert(!ur_decode_dual_input(standard,extended,&p) && !p.present && !p.left && !p.right);

    char text[12] = "RADIO";
    uint8_t len = 5u, cursor = 5u;
    assert(ur_text_insert(text, sizeof(text), &len, &cursor, '!'));
    assert(!strcmp(text, "RADIO!"));
    assert(ur_text_command(text, sizeof(text), &len, &cursor, UR_EDIT_LEFT));
    assert(ur_text_command(text, sizeof(text), &len, &cursor, UR_EDIT_BACKSPACE));
    assert(!strcmp(text, "RADI!"));
    assert(ur_text_command(text, sizeof(text), &len, &cursor, UR_EDIT_HOME));
    assert(ur_text_command(text, sizeof(text), &len, &cursor, UR_EDIT_DELETE));
    assert(!strcmp(text, "ADI!"));
    puts("PASS: text editor and custom SNES mouse decoding");
    return 0;
}
