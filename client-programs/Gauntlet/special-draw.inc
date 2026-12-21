#include "dragon_presentation.h"
/* These objects were sprites on the NES. Keep their colors independent
 * of wall/monster background palettes, sharing the existing cache cells. */
#if !GAUNTLET_TAS_COMPAT
extern void SpecialDraw(void);
#else
static void SpecialDraw(void){
    if(dragon_scene>DRAGON_EXPLOSION_FIELDS)return;
    u8 count=dragon_scene?19:SpiRamReadU8(0,11824);if(!count)return;
    for(u8 n=0;n<count;++n){
        u8 index=(n+(dragon_scene?dragon_scene:monster_tick))%count;
        u8 family,pose,height=16;u16 px,py;
        if(dragon_scene){
            u8 event[3];Read(SPECIAL_BANK+384+(u16)index*3,event,3);
            u8 age=dragon_scene-1-event[0];if(age>=28)continue;
            family=0;pose=age>>2;px=176+event[1];py=144+event[2];
        }else{
        u8 slot=SpiRamReadU8(0,11825+index);
        Monster m;extern void Get(u8,Monster *);Get(slot,&m);
        if(m.kind==25){family=0;pose=m.direction;px=(u16)m.x*8;py=(u16)m.y*8;}
        else if(m.kind==27){
            family=1;height=24;u8 state=m.direction,direction=state&7;
            pose=(direction*2)|(!(state&248)||((u8)game_frame>>1)==slot);
            px=(u16)m.x*8+(s8)SpiRamReadU8(1,(u16)SPECIAL_BANK+9+direction);
            py=(u16)m.y*8+(s8)SpiRamReadU8(1,(u16)SPECIAL_BANK+16+direction)+1;
        }else if(SpiRamReadU8(0,15808+slot)==75){
            family=2;pose=0;
            px=(u16)SpiRamReadU8(1,(u16)LEVEL_NES_RAM+0x480+slot)*2;
            py=(u16)SpiRamReadU8(1,(u16)LEVEL_NES_RAM+0x500+slot)*2;
        }else continue;
        }
        u16 relative=(px-cached_x*8+16)&511;
        px=(cached_x+64)*8+relative-16;
        if(relative>=264||py+height-1<(cached_y+1)*8U||py>=(cached_y+25)*8U)continue;
#if GAUNTLET_DEADLINE_YIELD
        if(RenderCheckpoint(12))RenderResume();
#endif
        u8 *art=s240_pair_lut,*slots=art+200;
        Read(HERO_PALETTES+32,art+160,32);art[153]=art[155]=0;
#if !GAUNTLET_TAS_COMPAT
        extern void HeroSlotsMasked(u16 px,u16 py,u8 height,u8 *slots,u16 mask);
        u16 mask=family==1?SpiRamReadU16(1,(u16)SPECIAL_BANK+2065+pose*2):65535;
        HeroSlotsMasked(px,py,height,slots,mask);
#else
        HeroSlots(px,py,height,slots);
#endif
        u8 ref=family==2?0:SpiRamReadU8(1,(u16)SPECIAL_BANK+32+(family?9:0)+pose);
        u16 address=(u16)SPECIAL_BANK+(family==1?512+(u16)(ref&127)*96:family==2?1280:64+(u16)(ref&127)*64);
        Read(SPECIAL_MAPS+family*4,art+212,4);
        SpiReadSmall1(address,art,height*4);
        extern void SpecialPixels(u8 *art,const u8 *map,u8 bytes);
        SpecialPixels(art,art+212,height*4);
        extern void SpecialMirror(u8 *art,u8 rows);
        if(ref&128)SpecialMirror(art,height);
#if !GAUNTLET_TAS_COMPAT
        ComposeHeroRows(art,slots,px&7,py&7,0,height);
#else
        for(u8 y=0;y<height;++y){u8 yy=y+(py&7);ComposeHeroRow(art+(u16)y*8,slots+(yy>>3)*3,s240_cache+(u16)(yy&7)*256,px&7,0,8);}
#endif
        art[153]=art[155]=0;
    }
    Read(HERO_PALETTES+32,s240_pair_lut+160,32);
}
#endif
