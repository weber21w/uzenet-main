#include <string.h>
#include "hud.h"
#include "hud_tiles.h"

u8 hudVram[HUD_PAGES][HUD_PAGE_BYTES];
volatile u8 hudFrontPage;
static u8 hudBuildPage;

static void put(u8 col,u8 row,u8 tile){
    if(col<HUD_COLS && row<HUD_ROWS) hudVram[hudBuildPage][(u8)(row*HUD_COLS+col)]=tile;
}

static u8 clamp99(u8 v){ return v>99u?99u:v; }

static void putBigDigit(u8 col,u8 digit){
    u8 t=(u8)(HUD_TILE_BIGDIGIT_BASE+(u8)(digit*2u));
    put(col,0,t);
    put(col,1,(u8)(t+1u));
}

static void putSmallWhite(u8 col,u8 row,u8 digit){
    put(col,row,(u8)(HUD_TILE_SMALLDIGIT_WHITE_BASE+digit));
}

static void putSmallGreen(u8 col,u8 row,u8 digit){
    u8 base=col==25u?HUD_TILE_SMALLDIGIT_SPLIT_BASE:HUD_TILE_SMALLDIGIT_GREEN_BASE;
    put(col,row,(u8)(base+digit));
}

void HUD_Init(void){
    memset(hudVram,0,sizeof(hudVram));
    hudFrontPage=0;
    hudBuildPage=1;
}

void HUD_Clear(void){
    hudBuildPage=(u8)(hudFrontPage^1u);
    memset(hudVram[hudBuildPage],HUD_TILE_BLANK,HUD_PAGE_BYTES);
}

void HUD_Gameplay(u16 level,u8 saved,u8 required,const u8 *skills,u8 skillCount,
                  u8 current,u8 window,u8 paused,u8 hoverSkill,u8 blinkOn,
                  u8 versus,u8 score0,u8 score1,u8 timed,u16 timeRemaining){
    u8 i;
    (void)hoverSkill; /* Pointer hover is drawn in the playfield, not the HUD. */
    (void)blinkOn; /* Selection is a steady underline, never a missing icon. */
    HUD_Clear();

    /* Each 24x16 slot: distinct tool above a shared worker silhouette, plus
     * two full-height counters. The selected worker has a steady underline. */
    for(i=0;i<8u;i++){
        u8 skill=(u8)(window+i);
        u8 col=(u8)(i*3u);
        u8 icon,count,tens,ones;
        if(skill>=skillCount) continue;

        /* Zero-count skills retain their pictogram and explicit 00 counter. */
        icon=(u8)(HUD_TILE_ICON_NORMAL_BASE+skill);
        put(col,0,icon);
        put(col,1,skill==current?HUD_TILE_ICON_SELECTED_BODY:HUD_TILE_ICON_BODY);

        count=clamp99(skills[skill]);
        tens=(u8)(count/10u);
        ones=(u8)(count%10u);
        putBigDigit((u8)(col+1u),tens);
        putBigDigit((u8)(col+2u),ones);
    }

    /* Bright white pairs with an explicit colon: SAVED:REQUIRED in solo,
     * P1:P2 in versus. The colon is part of the left ones tile. */
    if(versus){
        score0=clamp99(score0); score1=clamp99(score1);
        putSmallGreen(24,0,(u8)(score0/10u));
        putSmallGreen(25,0,(u8)(score0%10u));
        putSmallWhite(26,0,(u8)(score1/10u));
        putSmallWhite(27,0,(u8)(score1%10u));
    }else{
        saved=clamp99(saved); required=clamp99(required);
        putSmallGreen(24,0,(u8)(saved/10u));
        putSmallGreen(25,0,(u8)(saved%10u));
        putSmallWhite(26,0,(u8)(required/10u));
        putSmallWhite(27,0,(u8)(required%10u));
    }

    if(timed){
        u16 minutes=(u16)(timeRemaining/60u);
        u8 seconds=(u8)(timeRemaining%60u);
        if(minutes>99u){ minutes=99u; seconds=59u; }
        /* MM : SS. For the usual <10-minute case, P can
         * occupy the otherwise-zero tens position while paused. */
        if(paused && minutes<10u) put(24,1,HUD_TILE_SYM_P);
        else putSmallGreen(24,1,(u8)(minutes/10u));
        putSmallGreen(25,1,(u8)(minutes%10u));
        putSmallWhite(26,1,(u8)(seconds/10u));
        putSmallWhite(27,1,(u8)(seconds%10u));
    }else{
        /* The pack currently has fewer than 1000 solo entries.  L### uses all
         * four cells; P### replaces the label while paused without hiding the
         * level number. */
        level++;
        if(level>999u) level=999u;
        put(24,1,paused?HUD_TILE_SYM_P:HUD_TILE_SYM_L);
        putSmallWhite(25,1,(u8)((level/100u)%10u));
        putSmallWhite(26,1,(u8)((level/10u)%10u));
        putSmallWhite(27,1,(u8)(level%10u));
    }
}

void HUD_Publish(void){
    /* A one-byte page flip is atomic on AVR. The scanline routine latches this
     * selector once before drawing the 16 HUD lines. */
    hudFrontPage=hudBuildPage;
}

u8 *__attribute__((noinline)) HUD_BackScratch(void){
    return hudVram[(u8)(hudFrontPage^1u)];
}

#ifdef MEGALEMMINGS_HOST
u8 HUD_HostCell(u8 col,u8 row){
    if(col>=HUD_COLS || row>=HUD_ROWS) return 0;
    return hudVram[hudFrontPage][(u8)(row*HUD_COLS+col)];
}
#endif
