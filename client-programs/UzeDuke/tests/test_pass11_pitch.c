#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>
#define WITH_LINK_CHAT 1
#define DOOM_MAP 1
#define main doom_game_main
#include "../UzeDuke.c"
#undef main

/* Only the tiny pure/static subset below is retained by --gc-sections. */
int main(void){
    static const int shears[] = {-16,-8,-3,0,3,8,16};
    static const int depths[] = {8,16,32,64,96,127};
    for(unsigned si=0;si<sizeof(shears)/sizeof(shears[0]);++si){
        const int sh=shears[si];
        const int8_t q4=doom_clamp_pitch_q4(sh*4);
        view_shear_px=(int8_t)sh;
        eye_z=0;
        for(unsigned di=0;di<sizeof(depths)/sizeof(depths[0]);++di){
            const int dps=depths[di];
            const int dwad=dps*8;
            const int16_t z88=doom_pitch_dz88((int16_t)dwad,q4);
            const uint16_t sc=doom_depth_scale((int16_t)dps);
            const int y=doom_project_y88(z88,sc);
            assert(y>=DOOM_HALF_H-1 && y<=DOOM_HALF_H+1);
        }
    }

    {
        DoomSegRuntime s={0,1,0,16,0,16,DOOM_SEG_TWOSIDED,0};
        assert(!doom_seg_blocks_shot(&s,8<<8));
        assert(doom_seg_blocks_shot(&s,0));
        assert(doom_seg_blocks_shot(&s,16<<8));
        s.bf=10;
        assert(doom_seg_blocks_shot(&s,9<<8));
        assert(!doom_seg_blocks_shot(&s,11<<8));
    }

    {
        DoomPlayer t={0};
        t.active=1u;
        t.x88=(int32_t)100*32;
        t.y88=0;
        t.z88=0;
        /* Horizontal center ray at eye-height crosses the test target. */
        assert(doom_trace_player_t10(&t,DOOM_MAP_CENTER_X,DOOM_MAP_CENTER_Y,
                                     DOOM_MAP_CENTER_X+200,DOOM_MAP_CENTER_Y,
                                     4<<8,4<<8)<=1024u);
        /* A ray far above the player must miss despite identical XY. */
        assert(doom_trace_player_t10(&t,DOOM_MAP_CENTER_X,DOOM_MAP_CENTER_Y,
                                     DOOM_MAP_CENTER_X+200,DOOM_MAP_CENTER_Y,
                                     20<<8,20<<8)>1024u);
    }

    puts("PASS: Y-shear pitch alignment, portal-height shot blocking, vertical player hit test");
    return 0;
}
