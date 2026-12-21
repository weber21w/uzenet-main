#include <avr/pgmspace.h>
#include <string.h>

#ifndef MAP
#define MAP 4
#endif

#if MAP == 20
#include "data/graphics/map20/defines.inc"
#endif

#include "arena_layout.h"
#include "data/graphics/pallet.inc"
#include "data/strings.inc"
#include "data/graphics/mapincludes.inc"
#include "data/graphics/spriteoffsets.inc"
#include "data/graphics/gui/guitiles.inc"
#include "data/graphics/sprites.inc"
#include "data/graphics/frames.inc"
#include <uzebox.h>
#include <stdint.h>

#include "data/patches.inc"
#include "data/music.inc"
#include "musicstream.h"

#include "engine.h"


/* Manual sprite preparation must never consume a VSync that happened while
 * ProcessSprites() was still running.  Discard any stale boundary and require
 * a genuinely new one, so an occasional overrun drops one frame and immediately
 * regains phase instead of starting the next frame already late. */
static void WaitFreshVsync(void){
#if STACK_DIAG
   if(GetVsyncFlag()) VideoModeDiagNoteMissedFrame();
#endif
   ClearVsyncFlag();
   while(!GetVsyncFlag()){}
   ClearVsyncFlag();
}

int main(){
   /* The bundled kernel leaves DDRC black until the first explicit FadeIn(). */
   InitStackWatermark();
   EngineInit();

  
 
GAME_TOP:
      /* Before a new logical frame reads or mutates VRAM-backed gameplay/map
         state, force any published RAM-tile overlays from the previous frame
         back to their underlying logical tiles. */
      RestoreBackground();
      manual_sprite_processing=0;

      Input();
      Gui();
      if(!gamestate)
         goto GAME_TOP;
      Logic();
      /* Logic may contain legacy blocking waits (level construction, round
         transitions), so leave automatic VSync sprite handling enabled through
         Logic().  Once state is final, claim sprite ownership and build the
         frame immediately: there is deliberately no WaitVsync() between Logic
         and ProcessSprites(). */
      manual_sprite_processing=1;
      Render();
      LevelSpecial();
      /* If input/logic/rendering already consumed the current frame, do not
         begin the RAM-tile compositor late. Discard that stale boundary and
         give ProcessSprites() a clean full-frame budget. */
      if(GetVsyncFlag())
         WaitFreshVsync();
      ProcessSprites();
      WaitFreshVsync();
   goto GAME_TOP;

  

   return 0;
}
