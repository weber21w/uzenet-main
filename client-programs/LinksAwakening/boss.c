/* Native Moldorm arena, also used by the bundled Tail Cave fight. */
#define BOSS_ARENA 1
#include <uzebox.h>
#include <avr/pgmspace.h>
#include "default/boss/boss.h"
void ArenaDrain(void);
void ArenaRead(u8 slot,u16 cell);
extern void ArenaRestore(void);
extern void ArenaFinish(void);
u8 arena_restoring;
u8 arena_current=254;
volatile u8 arena_used,arena_passes;
extern const u8 boss_expand[],link_expand[],blade_expand[];
extern const u8 arena_bg_expand[];
#define arena_bounds ((u8*)(actors+3)) /* The four unused six-byte actor slots. */
#define main NativeMain
#include "combat.c"
#undef main

#define HISTORY 0x4d00U
volatile u8 boss_index,boss_pause,boss_auto,boss_pose,boss_scene;
volatile u16 boss_death,boss_cycles;
/* Collision and rendering share the four original history samples per field. */
static u16 boss_x,boss_y,arena_previous[2],boss_parts[4];
static u8 arena_missed;
#if CHAIN_IMAGE == 3
static u8 boss_fall,boss_reward;
#endif
static const s8 boss_dx[16] PROGMEM={16,14,12,6,0,-6,-12,-14,-16,-14,-12,-6,0,6,12,14};
static const s8 boss_dy[16] PROGMEM={0,6,12,14,16,14,12,6,0,-6,-12,-14,-16,-14,-12,-6};
static const u8 boss_delay[4] PROGMEM={12,24,36,46};
static const u8 boss_variants[8] PROGMEM={6,7,0,1,2,3,4,5};

void ArenaRead(u8 slot,u16 cell){
    u16 at=FRAMEBUFFER+(cell/20)*640+(cell%20)*4;
    for(u8 y=0;y<8;++y)SpiRamReadInto(1,at+(u16)y*80,pixels[slot]+y*4,4);
}
void ArenaDrain(void){
    if(!live_count)return;
    if(live_count>live_peak)live_peak=live_count;
    Flush();
    for(u8 i=0;i<live_count;++i){u16 cell=cells[i];vram[cell]=(vram[cell]&128)?255:arena_current;}
    live_count=0;++arena_passes;memset(arena_bounds,0xf0,18);
}

static void BossParts(void){
    for(u8 part=0;part<4;++part)
        boss_parts[part]=SpiRamReadU16(1,HISTORY+(u16)((boss_index-pgm_read_byte(boss_delay+part))&127)*2);
}
static inline __attribute__((always_inline)) u16 BossPosition(u8 part){
    return part?boss_parts[part-1]:actors[1].x|((u16)actors[1].y<<8);
}
static void BossReset(void){
    actors[0]=(Actor){48,80,1,6,0,0};actors[2]=(Actor){96,80,1,6,0,0};
    actors[1]=(Actor){64,48,0,4,0,0};boss_x=64*16;boss_y=48*16;
    boss_index=boss_death=boss_pause=0;boss_pose=6;
    for(u16 i=0;i<128;++i)SpiRamWriteU16(1,HISTORY+i*2,64|(48U<<8));
    BossParts();
    attack=invincible=0;hud_health=255;OpeningHud();if(CHAIN_IMAGE!=3)OpeningTile(358,167);
    MusicHold(0x19);
}
#if CHAIN_IMAGE == 3
static u8 BossPit(Actor *a){return physics[((a->y+12)>>4)*10+((a->x+8)>>4)]==0x51;}
static void BossGround(Actor *a){
    if(!jump_time && BossPit(a)){
        boss_fall=96;a->stun=0;Sfx(SFX_FALL);
    }
}
#endif
static void ArenaPlayer(u8 who,u16 keys){
    Actor *a=actors+(who?2:0);u16 pressed=keys&~arena_previous[who];arena_previous[who]=keys;
#if CHAIN_IMAGE == 3
    if((boss_scene && boss_reward) || (!boss_scene && boss_reward==2))return;
#endif
    if(a->stun)--a->stun;if(a->frame)--a->frame;
    if(!a->hp)return;
#if CHAIN_IMAGE == 3
    if(!who){
        if(boss_fall){
            if(!--boss_fall){
                /* Side-view pit warps use Link's original Y as destination X. */
                u8 x=a->y+8;
                if(x>144)x=144;
                SpiRamReadInto(0,DUNGEON_META+8,sprite,8);
                ChainWarp(sprite[3],sprite[4],x,sprite[6]);
            }
            return;
        }
        if((pressed&BTN_A) && (keys&BTN_B) && !a->stun && !jump_time &&
           (SpiRamReadU8(1,TAIL_ITEMS+selection)&2)){
            jump_time=32;pressed&=~BTN_A;Sfx(SFX_JUMP);
        }
        if(jump_time)--jump_time;
    }
#endif
    if(pressed&BTN_A && !a->stun){a->stun=14;Sfx(SFX_SWORD);}
    if(a->stun){
#if CHAIN_IMAGE == 3
        if(!who)BossGround(a);
#endif
        return;
    }
    s8 dx=!!(keys&BTN_RIGHT)-!!(keys&BTN_LEFT),dy=!!(keys&BTN_DOWN)-!!(keys&BTN_UP);
    if(dx){a->dir=dx>0?3:2;Move(a,dx,0);}if(dy){a->dir=dy>0?0:1;Move(a,0,dy);}
#if CHAIN_IMAGE == 3
    if(!who)BossGround(a);
#endif
}
static void BossUpdate(void){
    Actor *b=actors+1;
    if(boss_death){
        if(boss_death<224){++boss_death;if(!(boss_death&31))Sfx(SFX_EXPLODE);if(boss_death==208)MusicHold(0x5e);}
        return;
    }
    if(boss_pause){BossParts();return;}
    if(b->frame)--b->frame;
    for(u8 step=0;step<(b->hp<2?2:1);++step){
        boss_index=(boss_index+1)&127;SpiRamWriteU16(1,HISTORY+(u16)boss_index*2,b->x|((u16)b->y<<8));
        if(!b->frame){
            if(!(opening_tick&31))b->dir=(b->dir+((opening_tick&32)?1:15))&15;
            s16 x=boss_x+(s8)pgm_read_byte(boss_dx+b->dir),y=boss_y+(s8)pgm_read_byte(boss_dy+b->dir);
            if(x<16*16 || x>128*16){b->dir=(16-b->dir+8)&15;x=boss_x;}
            if(y<16*16 || y>88*16){b->dir=(16-b->dir)&15;y=boss_y;}
            boss_x=x;boss_y=y;b->x=x>>4;b->y=y>>4;
        }
    }
    BossParts();
    boss_pose=pgm_read_byte(boss_variants+(b->dir>>1));
    if(!(opening_tick%(b->hp<2?11:16)))Sfx(SFX_ROAM);
    u16 tail=BossPosition(4);
    for(u8 who=0;who<2;++who){Actor *a=actors+(who?2:0);if(!a->hp)continue;
        s16 sx=a->x+Dx(a->dir)*12,sy=a->y+Dy(a->dir)*12;
        if(a->stun && !b->frame && Near(sx<0?0:sx>144?144:sx,sy<0?0:sy>112?112:sy,tail,tail>>8,13)){
            --b->hp;b->frame=64;Sfx(SFX_HIT);if(CHAIN_IMAGE!=3)OpeningTile(358,163+b->hp);
            if(!b->hp){boss_death=1;Sfx(SFX_EXPLODE);break;}
        }
#if CHAIN_IMAGE == 3
        if(!who && (jump_time || boss_fall))continue;
#endif
        for(u8 part=0;part<5;++part){u16 pos=BossPosition(part);u8 x=pos,y=pos>>8;
            if(a->stun && !b->frame && Near(sx,sy,x,y,part?12:22))Sfx(SFX_POKE);
            if(!a->frame && Near(a->x,a->y,x,y,part?12:22)){
                a->hp=a->hp>2?a->hp-2:0;a->frame=60;Sfx(SFX_HURT);break;
            }
        }
    }
}
static void ArenaLink(Actor *a,u8 remote){
#if CHAIN_IMAGE == 3
    if(!remote && boss_scene && boss_reward){
        if(boss_reward<4){Draw(a->x,a->y,BOSS_HOLD);Draw(a->x,a->y>=12?a->y-12:0,BOSS_CELLO);}
        return;
    }
    if(!remote && !boss_scene && boss_reward==2){
        Draw(a->x,a->y,BOSS_HOLD);
        Draw(a->x,a->y>=12?a->y-12:0,BOSS_HEART);
        return;
    }
    if(!remote && boss_fall){
        u8 elapsed=96-boss_fall;
        if(elapsed<64)Draw(a->x,a->y,BOSS_FALL+(elapsed<32?elapsed>>4:2));
        return;
    }
#endif
    if(!a->hp || (a->frame&4))return;
    u8 draw_y=a->y;
#if CHAIN_IMAGE == 3
    if(!remote && jump_time){
        u8 lift=((u16)jump_time*(32-jump_time))>>5;
        draw_y=draw_y>lift?draw_y-lift:0;
    }
#endif
    if(a->stun){
        const s8 *f=swing_frames[a->dir*3+(a->stun>11?0:a->stun>8?1:2)];
        for(u8 i=0;i<2;++i){
            s16 x=a->x+(s8)pgm_read_byte(f+2+i*2),y=draw_y+(s8)pgm_read_byte(f+3+i*2);
            Draw(x<0?0:x>144?144:x,y<0?0:y>112?112:y,pgm_read_byte(f+i));
        }
    }else Draw(a->x,draw_y,(remote?128:0)+13+a->dir*2+((opening_tick>>3)&1));
}
#if CHAIN_IMAGE == 3
static void BossRewardUpdate(void){
    if(boss_death<224)return;
    Actor *b=actors+1,*a=actors;
    if(!boss_reward){
        SpiRamWriteU8(1,TAIL_ITEMS+selection,SpiRamReadU8(1,TAIL_ITEMS+selection)|TAIL_MOLDORM_CLEAR);
        if(b->x<16)b->x=16;if(b->x>128)b->x=128;
        if(b->y<16)b->y=16;if(b->y>96)b->y=96;
        boss_x=0;b->dir=16;boss_reward=1;
        for(u8 p=0;p<8;++p){
            live_palette[p*16+12]=BOSS_HEART_COLOR1;
            live_palette[p*16+13]=BOSS_HEART_COLOR2;
            live_palette[p*16+15]=BOSS_HEART_COLOR3;
        }
    }else if(boss_reward==1){
        /* Original pickup gravity: 4-bit fraction, gravity 2, half bounce. */
        s16 z=(s16)boss_x+(s8)b->dir;s8 velocity=(s8)b->dir-2;
        if(z<0){z&=15;velocity=~(velocity>>1);if(velocity<7)velocity=0;}
        boss_x=z;b->dir=velocity;
        if(!jump_time && !boss_fall && Near(a->x,a->y,b->x,b->y,10)){
            boss_reward=2;b->frame=0x70;a->dir=0;a->stun=a->frame=0;
            MusicHold(0x25);
        }
    }else if(boss_reward==2 && !--b->frame){
        u8 items=SpiRamReadU8(1,TAIL_ITEMS+selection);
        if(!(items&TAIL_HEART_CONTAINER)){
            if(max_health[selection]<28)max_health[selection]+=2;
            SpiRamWriteU8(1,TAIL_ITEMS+selection,items|TAIL_HEART_CONTAINER);
        }
        a->hp=MaxHealth();boss_reward=3;MusicHold(0x18);
    }
}
#endif
#if CHAIN_IMAGE == 3
static void CelloDialogue(u8 record){
    SpiRamReadInto(0,16000U+(u16)record*160+128,sprite,32);
    SpiRamWriteFrom(1,ROOM_TEXT+128,sprite,32);
    SpiRamReadInto(0,16000U+(u16)record*160,sprite,128);
    OpenRoomDialogue();
}
static void CelloDialogInput(u16 pressed){
    if(dialogue_char<32){
        if(pressed&(BTN_A|BTN_B)){while(dialogue_char<32)DialogueLetter();}
        else if(!(opening_tick&1))DialogueLetter();
    }else if(pressed&(BTN_A|BTN_B)){
        Sfx(SFX_PAGE);
        if(++dialogue_page<dialogue_pages)DialogueBox();
        else{
            dialogue=0;
            if(boss_reward==1)DialogueRestore();
            else boss_reward=5;
        }
    }
}
static void CelloColor(void){
    u8 at=(opening_tick>>3)&15;
    for(u8 p=0;p<8;++p){
        live_palette[p*16+12]=0;
        live_palette[p*16+13]=pgm_read_byte(cello_colors+at*2);
        live_palette[p*16+15]=pgm_read_byte(cello_colors+at*2+1);
    }
}
static void CelloUpdate(u16 keys,u16 pressed){
    Actor *a=actors,*b=actors+1;
    if(boss_reward<3)CelloColor();
    if(dialogue){CelloDialogInput(pressed);return;}
    if(!boss_reward){
        if(!jump_time && Near(a->x,a->y,b->x,b->y,10)){
            boss_reward=1;boss_death=0x68;a->dir=0;a->stun=a->frame=0;MusicHold(0x1b);
        }else if(a->y==112 && (keys&BTN_DOWN))ChainWarp(0,5,a->x,0);
    }else if(boss_reward==1){
        if(boss_death>16){
            if(--boss_death==16){
                SpiRamWriteU8(1,TAIL_ITEMS+selection,SpiRamReadU8(1,TAIL_ITEMS+selection)|TAIL_FULL_MOON_CELLO);
                boss_death=15;CelloDialogue(0);
            }
        }else if(music_end && GbStreamFrameIndex>=music_end){
            boss_reward=2;boss_death=255;b->frame=b->dir=0;
            for(u8 i=0;i<3;++i)boss_parts[i]=0xffff;
            MusicHold(0x20);
        }
    }else if(boss_reward==2){
        for(u8 i=0;i<3;++i)if((u8)boss_parts[i]<56)++boss_parts[i];
        if(!b->frame){
            b->frame=24;
            for(u8 i=0;i<3;++i)if((u8)boss_parts[i]>=56){
                boss_parts[i]=((u16)(++b->dir&1)<<8)|((opening_tick&8)?512:0);break;
            }
        }
        --b->frame;
        if(!--boss_death){
            boss_reward=3;boss_death=512;
            SpiRamWriteFrom(1,0x5000U,live_palette,128);
        }
    }else if(boss_reward==3){
        --boss_death;u16 elapsed=512-boss_death;
        if(elapsed>=192 && !(elapsed&7)){
            u8 step=(elapsed-192)>>5;if(step>7)step=7;
            SpiRamReadInto(1,0x5000U,pixels,128);
            for(u8 i=0;i<128;++i){
                u8 c=((u8*)pixels)[i],r=(c&7)+step,g=((c>>3)&7)+step,blue=(c>>6)+(step>>1);
                live_palette[i]=(r>7?7:r)|((g>7?7:g)<<3)|((blue>3?3:blue)<<6);
            }
        }
        if(boss_death==32){
            memset(pixels,0,1280);SpiRamWriteFrom(1,0x4800U,pixels,1280);
            SpiRamReadInto(0,ASSET_PALETTES+112,live_palette+112,16);
            boss_reward=4;CelloDialogue(1);
        }
    }else if(boss_reward==5 && !--boss_death){
        SpiRamReadInto(0,DUNGEON_META+8,sprite,8);
        a->dir=0;ChainWarp(sprite[3],sprite[4],sprite[5],sprite[6]);
    }
}
#endif
static void BossRender(void){
    live_busy=1;live_count=arena_used=arena_passes=0;
    cached_graphic=255;
    if(!boss_scene && boss_death<160){
        Actor *b=actors+1;
        for(u8 part=4;part;--part){
            if(boss_death && part<=boss_death/32)continue;
            u16 pos=BossPosition(part);Draw(pos,pos>>8,BOSS_BODY+(part<3?0:part==3?1:2+((opening_tick>>3)&1)));
        }
        for(u8 q=0;q<4;++q)Draw(b->x-8+(q&1)*16,b->y-8+(q>>1)*16,BOSS_HEAD+boss_pose*4+q);
    }
#if CHAIN_IMAGE == 3
    if(!boss_scene && boss_reward==1)Draw(actors[1].x,actors[1].y-(boss_x>>4),BOSS_HEART);
#endif
#if CHAIN_IMAGE == 3
    if(boss_scene && !boss_reward)Draw(actors[1].x,actors[1].y,BOSS_CELLO);
    if(boss_scene && boss_reward==2)for(u8 i=0;i<3;++i){
        u16 p=boss_parts[i];u8 age=p;
        if(age<56){
            s16 x=(s16)actors[0].x+((p&256)?-10-((age+3)>>2):10+(age>>2));
            s16 y=(s16)actors[0].y-8-(((u16)age*3+15)>>4);
            Draw(x<0?0:x>144?144:x,y<0?0:y>112?112:y,BOSS_SPARKLE+((p>>9)&1));
        }
    }
#endif
    ArenaLink(actors,0);ArenaLink(actors+2,1);
    if(!boss_scene && boss_death && boss_death<208){
        u16 pos=BossPosition(boss_death<128?(boss_death/32+1):0);
        DrawEffect(pos,pos>>8,ACTION_POOF+((boss_death>>3)&1));
    }
    /* Current sprites naturally fetch clean BG. Restore only last frame's
       uncovered cells afterwards, avoiding a second full restoration pass. */
    arena_restoring=1;
    ArenaRestore();
    arena_restoring=0;ArenaDrain();previous_count=arena_used;
    ArenaFinish();
    ++live_updates;live_busy=0;
}
#if CHAIN_IMAGE == 3
static u8 BossBundle(void){
    boss_scene=SpiRamReadU8(1,CHAIN_MAILBOX+__builtin_offsetof(ChainState,room))==1;
    if(!VisibleOpen("MOLDORM.DAT",0) || fs.fsize!=BOSS_BUNDLE_BYTES)return 0;
    return TransferFile(0,0,BOSS_ROOM_BYTES,1,0) &&
           TransferFile(1,BOSS_ATLAS,BOSS_BYTES,1,0) &&
           TransferFile(0,PARTS_BASE,PARTS_BYTES,1,0) &&
           TransferFile(1,0xc000U,BOSS_MUSIC_BYTES,1,0) &&
           TransferFile(1,0xdb00U,BOSS_DEFEAT_BYTES,1,0) &&
           TransferFile(SFX_BANK,SFX_BASE,SFX_BYTES,1,0) &&
           /* Dungeon index staging is idle here and rebuilt on Tail startup. */
           TransferFile(1,BOSS_FALL_ATLAS,BOSS_FALL_BYTES,1,0) &&
           TransferFile(1,0x7800U,BOSS_HEART_MUSIC_BYTES,1,0) &&
           TransferFile(1,0x8800U,BOSS_AFTER_MUSIC_BYTES,1,0) &&
           (!boss_scene || (TransferFile(0,0,BOSS_ROOM_BYTES,1,0) &&
             TransferFile(1,0x9200U,BOSS_OBTAIN_MUSIC_BYTES,1,0) &&
             TransferFile(1,0xa000U,BOSS_CELLO_MUSIC_BYTES,1,0)));
}
static void BossChainStart(void){
    ChainState state;
    if(!ChainRestore(&state)){live_error=7;return;}
    interior=240;world_room=state.room;
    actors[0]=(Actor){state.x,state.y,state.dir,state.hp,0,0};
    actors[2].hp=0;
    boss_fall=boss_reward=jump_time=0;hud_health=255;
    if(boss_scene){
        actors[1]=(Actor){64,32,0,0,0,0};boss_death=0;MusicHold(0x18);
    }else if(SpiRamReadU8(1,TAIL_ITEMS+selection)&TAIL_MOLDORM_CLEAR){boss_death=224;actors[1].x=72;actors[1].y=64;MusicHold(0x5e);}
    arena_previous[0]=Gamepad(0);arena_previous[1]=Gamepad(1);
}
#endif
int main(void){
#if LA_FIXED_VSYNC
    extern volatile u8 game_vsync_enabled;
    game_vsync_enabled=1;
#else
    SetUserPostVsyncCallback(MusicVsync);
#endif
    if(pf_mount(&fs)!=FR_OK)live_error=1;
    else if(SpiRamInitGetSize()<2)live_error=2;
#if CHAIN_IMAGE == 3
    else if(!ArchiveIndex() || !MusicIndex() || !BossBundle() ||
            !LoadFile(PSTR("TEXTFONT.DAT"),1,0x6000,TEXTFONT_BYTES) ||
            !LoadFile(PSTR("POWDER.DAT"),1,POWDER_BASE,POWDER_BYTES))live_error=3;
#else
    else if(!MusicIndex() || !LoadFile(PSTR("ARENA.DAT"),0,0,BOSS_ROOM_BYTES)
      || !LoadFile(PSTR("TEXTFONT.DAT"),1,0x6000,TEXTFONT_BYTES)
      || !LoadFile(PSTR("BOSSFX.DAT"),1,0,SFX_BYTES)
      || !LoadFile(PSTR("ARENART.DAT"),0,PARTS_BASE,PARTS_BYTES)
      || !LoadFile(PSTR("POWDER.DAT"),1,POWDER_BASE,POWDER_BYTES)
      || !LoadFile(PSTR("MOLDORM.GBR"),1,0xc000U,BOSS_MUSIC_BYTES)
      || !LoadFile(PSTR("DEFEAT.GBR"),1,0xdb00U,BOSS_DEFEAT_BYTES)
      || !LoadFile(PSTR("BOSS.DAT"),1,BOSS_ATLAS,BOSS_BYTES))live_error=3;
#endif
    if(!live_error){
        screen=4;opening_room=1;opening_phase=3;shields=swords=1;
        SpiRamReadInto(0,ASSET_ATTRIBUTES,attributes,360);
        SpiRamReadInto(0,ASSET_PHYSICS,physics,80);SpiRamReadInto(0,ASSET_PALETTES,live_palette,128);
        memset(vram,255,360);arena_restoring=1;
        for(u8 row=0;row<18;++row){
            live_count=0;memset(arena_bounds,0xf0,18);
            for(u8 x=0;x<20;++x)Cache((u16)row*20+x);
            Flush();memset(vram+(u16)row*20,255,20);
        }
        live_count=arena_restoring=0;BossReset();
#if CHAIN_IMAGE == 3
        BossChainStart();
#endif
        MusicEvents();
        ClearVsyncFlag();WaitVsync(1);live_enabled=1;
    }
    for(;;){
        /* A failed stress field must recover at a fresh Vsync rather than
           continually consume the pending flag from the missed field. */
        if(live_missed!=arena_missed){arena_missed=live_missed;ClearVsyncFlag();}
        WaitVsync(1);if(live_error)continue;
        asm volatile(".global boss_prepare_begin\nboss_prepare_begin:" ::: "memory");
        u16 k=Gamepad(0),pressed=k&~arena_previous[0];
#if CHAIN_IMAGE != 3
        if((pressed&BTN_START) && !(k&BTN_Y))BossReset();
        if(pressed&BTN_Y)boss_auto^=1;
#else
        (void)pressed;
        if(!actors[0].hp){actors[0].hp=RespawnHealth();ChainWarp(0,22,72,96);continue;}
        if(!boss_scene && boss_reward==3){ChainWarp(0,5,actors[0].x,actors[0].y);continue;}
#endif
        ++opening_tick;
#if CHAIN_IMAGE != 3
        LinkFrame();
#endif
        ChatFrame();ArenaPlayer(0,k);
        if(boss_auto){actors[2].x=96;actors[2].y=80;actors[2].dir=(opening_tick>>5)&3;actors[2].hp=6;actors[2].frame=0;}
        ArenaPlayer(1,boss_auto?((opening_tick&31)==0?BTN_A:0):Gamepad(1));
#if CHAIN_IMAGE == 3
        if(boss_scene)CelloUpdate(k,pressed);
        else{BossUpdate();BossRewardUpdate();}
#else
        BossUpdate();
#endif
        OpeningHud();BossRender();Music();MusicEvents();MusicService(0);
        asm volatile(".global boss_prepare_end\nboss_prepare_end:" ::: "memory");
    }
}
