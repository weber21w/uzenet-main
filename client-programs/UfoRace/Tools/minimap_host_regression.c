/* The alternating overlay must preserve the other checkerboard and every
 * pixel outside its bounds, on each frame and at world/mirror boundaries. */
#define UFORACE_SERIES_TEST_ONLY 1
#include "ufo_game_logic_host.c"
#include <assert.h>
#include <stdlib.h>
static void pixel(uint8_t* image,unsigned x,unsigned y,uint8_t on){
    unsigned index=x+(y>>3)*128;uint8_t bit=1u<<(y&7);
    if(on)image[index]|=bit;else image[index]&=(uint8_t)~bit;
}
int main(void){
    uint8_t before[1024],expected[1024];
    for(unsigned i=0;i<sizeof before;i++)before[i]=(i*37+91)&255;
    static const int xs[]={0,56,256,511},ys[]={0,56,128,255};
    unsigned cases=0;
    for(unsigned track=0;track<7;track++)for(unsigned position=0;position<4;position++){
        if(track==3)continue;
        g_local_player_id=position;UfSeriesBegin(15,1);g_series.track=track;
        for(unsigned i=0;i<4;i++){
            g_players[i].x=(int32_t)xs[i]*256;
            g_players[i].y=(int32_t)ys[i]*256;
        }
        unsigned neighbor=(position+1)&3;
        g_players[neighbor].x=g_player.x+(position? -4096:4096);
        g_players[neighbor].y=g_player.y;
        int px=xs[position]/16,py=ys[position]/16;
        g_minimap_phase=0;
        for(unsigned phase=0;phase<2;phase++){
            memcpy(sBuffer,before,sizeof before);memcpy(expected,before,sizeof before);
            unsigned selected=0;
            for(unsigned y=0;y<18;y++)for(unsigned x=0;x<18;x++)if(((x+y)&1)==phase){
                uint8_t road=x && y && x<17 && y<17 && UfGetTile(px-8+x-1,py-8+y-1)<8;
                pixel(expected,x,y,road);selected++;
            }
            assert(selected==162);pixel(expected,9,9,0);
            for(unsigned i=0;i<4;i++)if(i!=g_local_player_id){
                int mx=(g_players[i].x>>8)/16-px+9,my=(g_players[i].y>>8)/16-py+9;
                if(mx>=1 && mx<=16 && my>=1 && my<=16)pixel(expected,mx,my,0);
            }
            UfDrawMiniMap();assert(g_minimap_phase==(phase^1));
            if(memcmp(sBuffer,expected,sizeof expected)){
                for(unsigned i=0;i<sizeof expected;i++)if(sBuffer[i]!=expected[i]){
                    fprintf(stderr,"track=%u position=%u phase=%u byte=%u got=%02x expected=%02x\n",track,position,phase,i,sBuffer[i],expected[i]);break;
                }
                return 1;
            }cases++;
        }
    }
    printf("Minimap OK: %u frames, complementary checkerboards, fresh world retained, borders/markers/world edges/mirrors, no out-of-bounds writes; 128 tile samples per frame instead of 256\n",cases);
    const char* preview=getenv("UFO_MINIMAP_PREVIEW_DIR");
    if(preview){
        g_local_player_id=0;g_transport=UFORACE_TRANSPORT_NONE;
        UfSeriesBegin(1,1);UfSeriesPrepare();
        for(unsigned phase=0;phase<2;phase++){
            g_minimap_phase=phase;UfDrawPlay();
            char path[1024];snprintf(path,sizeof path,"%s/phase-%u.pgm",preview,phase);
            FILE* file=fopen(path,"wb");assert(file);fputs("P5\n128 64\n255\n",file);
            for(unsigned y=0;y<64;y++)for(unsigned x=0;x<128;x++)fputc(sBuffer[x+(y>>3)*128]&(1<<(y&7))?255:0,file);
            fclose(file);
        }
    }
    return 0;
}
