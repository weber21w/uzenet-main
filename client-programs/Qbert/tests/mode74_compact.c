/* Independently link this harness against the reference and compact games. */
#include <stddef.h>
#include <string.h>
#ifdef MODE74_COMPACT
#include "../mode74/CompactGame.c"
#else
#include "../Qbert.c"
#endif
u16 ReadJoypad(u8 p){(void)p;return 0;}
void CheckStart(u8 mode,u32 seed){QbertStartNetworkGame(mode,seed);}
void CheckStep(u8 a,u8 b){
 QbertSetPlayerInput(0,a&1,a&2,a&4,a&8,a&16,a&32);
 QbertSetPlayerInput(1,b&1,b&2,b&4,b&8,b&16,b&32);QbertTick();
}
void CheckLevel(u8 level){qbert.level=level;qbert.round=1;GameResetLevel(0);qbert.transition_value=128;}
void CheckDraw(void){QbertDraw();}
unsigned CheckExport(unsigned char *dest){
 unsigned prefix=offsetof(QbertGame,tile_state),start=offsetof(QbertGame,creatures);
 unsigned suffix=offsetof(QbertGame,rng)+sizeof(qbert.rng)-start;
 memcpy(dest,&qbert,prefix);
 memset(dest+offsetof(QbertGame,heights),0,sizeof(qbert.heights));
 memset(dest+offsetof(QbertGame,levelname),0,sizeof(qbert.levelname));
 for(unsigned y=0;y<16;y++)for(unsigned x=0;x<16;x++)
  dest[prefix+y*16+x]=*(u8 *)TileStateAt(x,y);
 memcpy(dest+prefix+256,((u8 *)&qbert)+start,suffix);
 return prefix+256+suffix;
}
unsigned CheckTileBytes(void){return sizeof(qbert.tile_state);}
