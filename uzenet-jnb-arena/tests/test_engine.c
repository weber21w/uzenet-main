#include "../engine.c"
#include <assert.h>
#include <stdio.h>
static void validate(const uint8_t world[44]){
    for(unsigned i=0;i<4;i++){
        uint8_t decoded[8];assert(world[11*i]==i);
        assert(jnb_stream_unpack(decoded,world+11*i));
    }
}
int main(void){
    Arena a,b,other;uint8_t x[44],y[44],scratch[44],pads[4];
    arena_init(&a,91);arena_init(&b,91);arena_init(&other,33);
    for(unsigned i=0;i<10000;i++){
        for(unsigned n=0;n<4;n++)pads[n]=(i*7+n)&7;
        unsigned mask=(i/97)&15;
        arena_step(&a,mask,pads,x);arena_step(&other,0,pads,scratch);
        arena_step(&b,mask,pads,y);
        assert(!memcmp(&a,&b,sizeof a) && !memcmp(x,y,44));validate(x);
    }
    /* Merely changing the input mask must not reset an occupant's score. */
    arena_init(&a,42);
    for(unsigned i=0;i<4;i++){
        a.rabbits[i].x=(32+64*i)*64;a.rabbits[i].y=16*64;
        a.rabbits[i].bumps=37+i;a.kills[i]=37+i;
    }
    memset(pads,0,4);
    for(unsigned mask=0;mask<16;mask++){
        arena_step(&a,mask,pads,x);
        for(unsigned i=0;i<4;i++)assert(a.rabbits[i].bumps==37+i);
    }
    /* A human receives a fresh score/timer and keeps every physical property. */
    for(unsigned slot=0;slot<4;slot++){
        a.kills[slot]=400+slot;a.rabbits[slot].bumps=40+slot;
        player_t physical=a.rabbits[slot];physical.bumps=0;
        arena_occupy(&a,slot,1000000);
        assert(!a.kills[slot] && !memcmp(&physical,&a.rabbits[slot],sizeof physical));
    }
    UnJnbArenaStats rates[4];a.kills[0]=10;
    arena_stats(&a,61000000,rates);assert(rates[0].kills==10 && rates[0].kph==600);
    arena_stats(&a,601000000,rates);assert(rates[0].kph==60);
    arena_occupy(&a,0,601000000);arena_stats(&a,601000001,rates);
    assert(!rates[0].kills && !rates[0].kph);
    a.kills[0]=UINT32_MAX;arena_stats(&a,602000000,rates);assert(rates[0].kph==65535);
    a.kills[0]=0;
    /* A real stomp keeps scoring beyond the cartridge's saturating byte. */
    for(unsigned total=254;total<=256;total++){
        arena_init(&a,42);a.kills[0]=total;a.rabbits[0].bumps=total>255?255:total;
        for(unsigned i=0;i<4;i++){
            a.rabbits[i].x=(i<2?48:192+48*(i-2))*64;
            a.rabbits[i].y=(i==1?72:64)*64;
            a.rabbits[i].state=0;a.rabbits[i].x_add=a.rabbits[i].y_add=0;
        }
        arena_step(&a,15,pads,x);assert(a.rabbits[1].state&STATE_DEAD);
        assert(a.kills[0]==total+1 && a.rabbits[0].bumps==255);
    }
    Arena frozen=a;
    for(unsigned i=0;i<1000;i++)arena_step(&a,0,pads,x);
    assert(memcmp(&a,&frozen,sizeof a)); /* Four bots keep an empty arena active. */
    puts("PASS native worlds: 10000 isolated/interleaved ticks, codec bounds, all ownership masks, fresh-occupant score/time resets, KPH arithmetic and empty-arena bots");
}
