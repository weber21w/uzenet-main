#pragma once
#include <stdint.h>
#define SURFACE_VOID (-32767-1)
/* Original NES isometric U/V pixels. Depth increases downwards. */
int16_t SurfaceDepth(int16_t u,int16_t v);

#ifdef MM_TERRAIN_TYPED
/* Raw captured NES sampler type, including bit-7 void and 255 undefined.
   SurfaceQuery shares the height/type cache and latches malformed/I/O faults. */
int16_t SurfaceQuery(int16_t u,int16_t v,uint8_t *type);
uint8_t SurfaceType(int16_t u,int16_t v);
#ifdef MM_SIM_CAMPAIGN
/* Checkpoint ID on solid contact, or 255 to retain the previous checkpoint.
   MHT4 shares this value with the existing height/type cell cache. */
int16_t SurfaceContact(int16_t u,int16_t v,uint8_t *type,uint8_t *checkpoint);
/* Also return the sampler's E6 grip flag and resolved BE force type for the
   slope aliases 14/15/23/24/25. Void retains its raw sampler type; other
   void/error outputs are checkpoint=255, grip=0, force=255. */
int16_t SurfacePhysicsContact(int16_t u,int16_t v,uint8_t *type,uint8_t *checkpoint,
                              uint8_t *grip,uint8_t *force);
/* Native controller sampling also preserves defined void heights, checkpoint
   and E6 grip. Only undefined/error samples return SURFACE_VOID. */
int16_t SurfacePlayerContact(int16_t u,int16_t v,uint8_t *type,uint8_t *checkpoint,
                             uint8_t *grip,uint8_t *force);
/* Native disappearing-floor D1 index, or 255 for an ordinary cell. */
uint8_t SurfacePhase(int16_t u,int16_t v);
/* Disappearing-floor ID 0..20, encoded spring ID 64..99, or 255. */
uint8_t SurfaceDynamicCell(int16_t u,int16_t v);
#endif
#endif
