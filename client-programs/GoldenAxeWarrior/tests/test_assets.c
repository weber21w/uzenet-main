/* Compare the real compositor and collision providers to uncompressed SMS
 * captures. Include render.c to exercise its private sprite path as well. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "game/render.c"
static uint8_t expected[4096];
int main(int argc,char **argv) {
    assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);
    uint8_t header[26];assert(fread(header,1,sizeof header,f)==sizeof header);
    assert(!memcmp(header,"GAWPIX3\0",8)&&header[8]==GAME_ROOM_COUNT);
    unsigned poses=header[9];
    for(unsigned room=0;room<GAME_ROOM_COUNT;room++) {
        Game g;memset(&g,0,sizeof g);g.room=room;g.health=24;g.x=g.y=-32;
        game_video_init();game_render(&g);
        for(unsigned y=0;y<160;y++)for(unsigned x=0;x<256;x++) {
            int color=fgetc(f);assert(color!=EOF);
            if(game_video_pixel(x,y)!=color){fprintf(stderr,"Background mismatch room %u at %u,%u\n",room,x,y);return 1;}
        }
        for(unsigned enemy=0;enemy<3;enemy++)for(unsigned i=0;i<80;i++) {
            int flags=fgetc(f);assert(flags!=EOF);
            for(unsigned bit=0;bit<8;bit++) {
                unsigned tile=i*8+bit,x=tile%32,y=tile/32;
                unsigned solid=enemy==2?game_shot_solid(room,x,y):enemy?game_enemy_solid(room,x,y):game_solid(room,x,y);
                if(solid!=((flags>>bit)&1)){fprintf(stderr,"Collision mismatch %u/%u at %u,%u\n",room,enemy,x,y);return 1;}
            }
        }
    }
    for(unsigned room=0;room<3;room++){
    Game marked;memset(&marked,0,sizeof marked);marked.room=room==2?GAME_CLEARING_ROOM:room?GAME_STATUE_ROOM:GAME_BURN_ROOM;
    marked.health=24;marked.x=marked.y=-32;memset(marked.burned,255,sizeof marked.burned);for(unsigned bit=game_burn_count(marked.room);bit<GAME_BURN_BYTES*8;bit++)marked.burned[bit>>3]&=~(1<<(bit&7));
    game_video_init();game_render(&marked);
    for(unsigned y=0;y<160;y++)for(unsigned x=0;x<256;x++) {
        int color=fgetc(f);assert(color!=EOF);
        if(game_video_pixel(x,y)!=color){fprintf(stderr,"Marked terrain mismatch at %u,%u\n",x,y);return 1;}
    }
    }
    for(unsigned pose=0;pose<poses;pose++)for(unsigned clip=0;clip<2;clip++) {
        assert(fread(expected,1,sizeof expected,f)==sizeof expected);
        for(unsigned bank=0;bank<2;bank++)for(unsigned remote=0;remote<2;remote++) {
            Game blank;memset(&blank,0,sizeof blank);blank.room=0;
            if(bank){while(blank.room<GAME_ROOM_COUNT-1&&!pgm_read_word(world_bases+blank.room))++blank.room;assert(pgm_read_word(world_bases+blank.room));}
            blank.health=24;blank.x=blank.y=-32;game_video_init();game_render(&blank);
            for(unsigned i=0;i<768;i++)vram[i]=pgm_read_byte(font_tiles)-active_base+GAME_RAM_TILES;
            sprite(clip?-1:35,clip?11:51,pose,remote);
            for(unsigned y=0;y<64;y++)for(unsigned x=0;x<64;x++) {
                uint8_t index=expected[y*64+x],color=index?header[10+index]:0;
                if(remote&&index)color=(color&63)|128;
                if(game_video_pixel(x,y)!=color){fprintf(stderr,"Sprite mismatch pose %u clip %u remote %u at %u,%u\n",pose,clip,remote,x,y);return 1;}
            }
        }
    }
    assert(fgetc(f)==EOF);fclose(f);
    printf("PASS source asset oracle: %u backgrounds, %u collision flags, %u poses with both tile windows, clipping and peer tint\n",GAME_ROOM_COUNT,GAME_ROOM_COUNT*32*20*3,poses);
    return 0;
}
