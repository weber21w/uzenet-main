/* Exercise every packed UI message against its original text and font. */
#include <assert.h>
#include <stdio.h>
#include "game/render.c"
static uint8_t font[4096],expected[256*192];
static unsigned word(FILE *f){unsigned lo=fgetc(f),hi=fgetc(f);assert(hi<256&&lo<256);return lo|(hi<<8);}
int main(int argc,char **argv){
    assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);char magic[8];assert(fread(magic,1,8,f)==8&&!memcmp(magic,"GAWUI2\0\0",8));
    unsigned count=word(f);assert(fread(font,1,sizeof font,f)==sizeof font);
    for(unsigned n=0;n<count;n++){
        unsigned offset=word(f),length=word(f),x=0,y=0;memset(expected,0,sizeof expected);
        for(unsigned i=0;i<length;i++){
            int c=fgetc(f);assert(c!=EOF);if(c=='\n'){x=0;y++;continue;}assert(c>=32&&c<=95&&x<32&&y<24);
            for(unsigned py=0;py<8;py++)for(unsigned px=0;px<8;px++)expected[(y*8+py)*256+x*8+px]=font[(c-32)*64+py*8+px];
            x++;
        }
        game_video_init();for(unsigned i=0;i<768;i++)vram[i]=pgm_read_byte(font_tiles)+GAME_RAM_TILES;
        text(0,0,offset);
        for(unsigned py=0;py<192;py++)for(unsigned px=0;px<256;px++)if(game_video_pixel(px,py)!=expected[py*256+px]){
            fprintf(stderr,"UI text mismatch message %u at %u,%u\n",n,px,py);return 1;
        }
    }
    assert(fgetc(f)==EOF);fclose(f);printf("PASS %u packed UI messages against original text/font pixels\n",count);
    /* Incremental dialogue transitions must match a freshly composed room,
     * including moving actors across its edge and the interior talk prompt. */
    Game g={0};g.room=6;g.x=136;g.y=112;g.health=g.mana=24;g.peer_room=255;
    static const uint8_t dialogs[]={0,TALK_NORTH,TALK_CRYSTALS,TALK_SHOP,TALK_ITEMS,0,TALK_NORTH,0};
    game_video_init();
    for(unsigned step=0;step<sizeof dialogs;step++){
        g.dialog=dialogs[step];g.enemies[0]=(Enemy){100,step&1?100:120,32,6,0,0,16,0};
        g.health=24-step;g.coins=step&1?9:255;
        game_render(&g);
        for(unsigned py=0;py<192;py++)for(unsigned px=0;px<256;px++)expected[py*256+px]=game_video_pixel(px,py);
        old_room=255;game_render(&g);
        for(unsigned py=0;py<192;py++)for(unsigned px=0;px<256;px++)assert(game_video_pixel(px,py)==expected[py*256+px]);
    }
    puts("PASS incremental dialogue open/change/shop/inventory/close, moving actors and talk prompt vs full composition");
    return 0;
}
