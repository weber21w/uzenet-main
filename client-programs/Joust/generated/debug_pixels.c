#include "joust7800_game.h"
#include "joust_video_mode3like.h"
#include <stdio.h>
int main(void){ ColdInit(); StartNewGameFromMenu(); JoustVideoMode3Like_Init(); JoustVideoMode3Like_BuildFrame(); const JoustVideoMode3LikeStats *s=JoustVideoMode3Like_GetStats(); printf("count=%u spans=%lu\n",s->sprite_count,(unsigned long)s->sprite_span_count); const JoustUzeboxSprite *sp=JoustVideoMode3Like_GetSprites(); for(int i=0;i<s->sprite_count;i++){int pix=0;for(int y=0;y<8;y++)for(int x=0;x<8;x++)pix+=JoustVideoMode3Like_ReadSpritePixel(&sp[i],x,y)!=0;printf("%u %u tile=%u bank=%u pix=%d\n",sp[i].x,sp[i].y,sp[i].tile,sp[i].tile_bank,pix);}return 0;}
