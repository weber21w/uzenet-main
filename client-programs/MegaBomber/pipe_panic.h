#ifndef MEGABOMBER_PIPE_PANIC_H
#define MEGABOMBER_PIPE_PANIC_H

#if MAP == 24

/* GameMaps[] keeps a compact logical pipe descriptor.  0xC0..0xDF are pipe
   tokens; their low nibble is the U/D/L/R connection mask.  Bit 4 is only an
   art-half selector for straight sections. */
static inline bool PipePanicIsToken(u8 t){
   return (t&0xE0U)==0xC0U;
}

static inline u8 PipePanicTokenAt(u8 x,u8 y){
   if(x<ARENA_START_X || x>ARENA_END_X || y<ARENA_START_Y || y>ARENA_END_Y)
      return 0;
   if(((u8)(x-ARENA_START_X)&1U) || ((u8)(y-ARENA_START_Y)&1U))
      return 0;
   u8 cx=(u8)((x-ARENA_START_X)>>1);
   u8 cy=(u8)((y-ARENA_START_Y)>>1);
   return pgm_read_byte(&GameMaps[(u16)cy*ARENA_W+cx]);
}

static inline u8 PipePanicMaskAt(u8 x,u8 y){
   u8 t=PipePanicTokenAt(x,y);
   return PipePanicIsToken(t)?(u8)(t&0x0FU):0;
}

static inline u8 PipePanicOpposite(u8 dir){
   if(dir==UP) return DOWN;
   if(dir==DOWN) return UP;
   if(dir==LEFT) return RIGHT;
   return LEFT;
}

static inline u8 PipePanicEndpointField(u8 e,u8 f){
   return pgm_read_byte(&PipePanicEndpoints[(u8)(e*PIPE_PANIC_ENDPOINT_STRIDE+f)]);
}

static inline u8 PipePanicEndpointX(u8 e){
   return (u8)(ARENA_START_X+(PipePanicEndpointField(e,0)<<1));
}
static inline u8 PipePanicEndpointY(u8 e){
   return (u8)(ARENA_START_Y+(PipePanicEndpointField(e,1)<<1));
}
static inline u8 PipePanicEndpointDir(u8 e){ return PipePanicEndpointField(e,2); }
static inline u8 PipePanicEndpointComponent(u8 e){ return PipePanicEndpointField(e,3); }

/* A ray travelling dir enters through the pipe's outward-facing opposite end.
   Return the authored endpoint record or 255 when this pipe face is closed. */
static inline u8 PipePanicFindEntry(u8 x,u8 y,u8 dir){
   if(!PipePanicMaskAt(x,y)) return 255;
   u8 cx=(u8)((x-ARENA_START_X)>>1);
   u8 cy=(u8)((y-ARENA_START_Y)>>1);
   u8 ep=pgm_read_byte(&PipePanicEndpointByCell[(u16)cy*ARENA_W+cx]);
   if(!ep) return 255;
   --ep;
   return (PipePanicEndpointDir(ep)==PipePanicOpposite(dir))?ep:255;
}

#endif
#endif
