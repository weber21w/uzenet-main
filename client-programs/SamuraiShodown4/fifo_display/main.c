/* GPL-3.0-or-later. Runtime walking/scrolling SPI compositor prototype. */
#include <uzebox.h>
#include <avr/pgmspace.h>
#include <string.h>
#include <stdlib.h>
#include <spiram.h>
#include <petitfatfs/pff.h>
#include <util/atomic.h>
#include "assets.h"
#include "archive_assets.h"
#include "frontend_assets.h"
#include "menu_assets.h"
#include "announcer_assets.h"
#include "stage_scroll.h"
#include "bus.h"
#include "frames.h"
#include "game.h"
#include "network.h"
#if SAMSHO4_BUILD
#include "samsho4_frontend.h"
#include "samsho4_combat_offset.h"
#define GAME_ROM_NAME "SAMSHO4.UZE"
static const u16 ss4_pose_bases[] PROGMEM=SS4_POSE_BASES;
static __attribute__((noinline)) u32 Ss4DescriptorAddress(u16 pose,u8 owner){
    return FRAME_TABLE_OFFSET+(owner?SS4_DESCRIPTOR_BYTES:0)+
        (u32)(pose-pgm_read_word(ss4_pose_bases+FighterIdentity(owner)))*14;
}
#else
#define GAME_ROM_NAME "SFA2.UZE"
#endif
static u16 load_step,load_fraction;
#include "input_queue.h"
#include "haptics.h"
#include "frame_budget.h"
/* Export only the state accessed by the optional assembly compositor. */
#if SFA2_ASM_ROW || SFA2_ASM_SPAN
#define COMPOSITOR_LINK
#else
#define COMPOSITOR_LINK static
#endif
#if SFA2_ASM_ROW
#define ROW_LINK
extern void Rows(void);
#else
#define ROW_LINK static
#define Rows Row
#endif
extern void AudioRefill(void);
extern void AudioStart(void),AudioTick(void),AudioGameEvents(void),MbAdpcmVsyncService(void);
extern void AudioStop(void),GameReloadFighters(void),FighterTableInvalidate(void);
extern void AudioSelectTrack(u8 fighter);
static void LoadSelectedAssets(void);
static u8 CopyDiskBank(u32 source,u32 address,u32 bytes);
static void LoadingBar(u32 bytes);
#if SFA2_NET
static void NetworkJoin(void);
static void NetworkError(void);
#endif
volatile u8 load_pixel;
static u8 loaded_fighters[2]={255,255};
static u8 loaded_stage=255,loaded_music=255,loaded_alternate;
static u16 loaded_versus=65535;
static u8 loaded_menu;
#if !SAMSHO4_BUILD
static const u16 menu_idle_ranges[][2] PROGMEM=MENU_IDLE_RANGES;
#endif
#if SAMSHO4_BUILD
static u8 DesiredMusic(void){
    if(!game_menu)return FighterIdentity(1);
    return game_menu==1?SS4_MUSIC_SELECT:game_menu==2?SS4_MUSIC_TITLE:255;
}
#else
static u8 DesiredMusic(void){return game_menu==2?(loaded_music==21?21:255):game_menu==3&&game.tick>=48?FIGHTER_COUNT+1:game_menu?FIGHTER_COUNT:FighterIdentity(1);}
#endif
static void SelectMusic(void){loaded_music=DesiredMusic();AudioSelectTrack(loaded_music);}
typedef struct {u32 normal,alternate,bytes;} FighterDiskBank;

extern u8 walk_palette[],walk_cache[];
#if SAMSHO4_BUILD
/* Persistent matchup stride: the SS4 descriptor scratch ends at byte 247. */
#define SS4_GRAPHICS_DELTA (*(u32 *)(walk_cache+248))
typedef char Ss4LoaderScratchFits[(sizeof(FATFS)+128<=248)?1:-1];
#endif
extern volatile u8 sync_phase,sync_pulse;
extern volatile u8 render_lines_count,first_render_line;
extern void WalkSpiBlit(u8 bank,u16 address,u8 *dst,u8 bytes);
volatile u8 walk_ready,walk_error,walk_busy,walk_missed;
volatile u8 walk_spi_banks;
volatile u32 walk_load_bytes;
volatile u16 walk_load_count;
volatile u16 walk_front=61,walk_presentations;
/* Published state belongs to the displayed buffer, for emulator inspection. */
volatile u8 walk_shown[6]; /* x0, x1, left0, left1, frame, camera */
/* Framebuffers occupy banks 61/62; byte arithmetic also keeps history
 * indexing narrow in the per-row path. */
COMPOSITOR_LINK u8 back=62;
/* Independent stage copies: only old/new fighter rectangles are repaired. */
typedef struct {u16 x;s8 y;u8 width,height;} Rect;
COMPOSITOR_LINK Rect history[2][2];
COMPOSITOR_LINK Rect current[2];
static u16 history_graphics[2][2],bounds_ids[2]={65535,65535};
COMPOSITOR_LINK u8 dirty_actor[2];
COMPOSITOR_LINK u8 history_camera[2],base_scroll,old_base_scroll;
COMPOSITOR_LINK s16 row_shift;
COMPOSITOR_LINK u32 scene_background;
COMPOSITOR_LINK u8 super_bg,history_bg[2]={255,255},repaint_part,history_banner[2];
COMPOSITOR_LINK u8 banner,banner_y=52,banner_dirty;
#if SAMSHO4_BUILD
/* SS4 announcements stay fixed, freeing their slide state for the camera. */
COMPOSITOR_LINK u8 camera_y,history_camera_y[2];
#define banner_slide 0
#else
COMPOSITOR_LINK u8 banner_slide,history_slide[2];
#endif
#if !SAMSHO4_BUILD
static const u8 scroll_rates[WALK_HEIGHT] PROGMEM=WALK_SCROLL_RATES;
#endif
ROW_LINK u8 RowCamera(u8 cam,u8 y){
    if(super_bg==253)return 120;
    if(super_bg>=2
#if SAMSHO4_BUILD
       &&super_bg!=5
#endif
      )return cam;
#if SAMSHO4_BUILD
    /* build_samsho4.py writes the same rate, 128, for every SS4 row. */
    (void)y;
    s16 offset=((s16)cam-120)*128;
#else
    u8 rate=pgm_read_byte(scroll_rates+y);
    /* Round symmetrically to a packed pixel pair. Truncating twice caused
     * one-sided stair steps and a twitch when crossing the center camera. */
    s16 offset=((s16)cam-120)*rate;
#endif
    return 120+(offset<0?-(((-offset+128)>>8)*2):((offset+128)>>8)*2);
}
#if WALK_HEIGHT == 128
/* Two displayed-buffer histories plus the scene under construction.
 * Bounds are relative to each pose, rounded out to packed pixel pairs. */
u8 bounds[3][2][WALK_HEIGHT][2];
typedef char LoaderSectorBufferFits[sizeof(bounds[2])>=512?1:-1];
#endif
u8 walk_scanrows[WALK_HEIGHT*3+3];
u8 * volatile walk_scanstart=walk_scanrows;
/* Selection uses source rows 17..126. Keep their physical screen positions.
 * All resident idle poses and both cursor colors fit inside this envelope. */
static void FrameWindow(void){
#if SAMSHO4_BUILD
    u8 crop=0;
#else
    u8 crop=game_menu==1?SFA2_SELECT_CROP:0;
#endif
    walk_scanstart=walk_scanrows+crop*3;
    SetRenderingParameters(FIRST_RENDER_LINE+crop,crop?SFA2_SELECT_HEIGHT:SFA2_VISIBLE_HEIGHT);
}
typedef struct {u32 address;u8 width,height,x;s8 y;} Actor;
COMPOSITOR_LINK Actor actors[2];
volatile Actor walk_actors[2];
u8 walk_vertical_flip[2];
u8 walk_first_actor;
volatile u8 walk_actions[2];
static u8 actions[2];
/* SD loading is finished before HUD/composition starts. The scanout kernel
 * never reads walk_cache, so reuse that 256-byte loader scratch for rows. */
#define row walk_cache
COMPOSITOR_LINK u8 line;
static FrameDescriptor frame_cache[2];
static u16 frame_ids[2]={0,48},cached_ids[2]={65535,65535};
static u8 remaining[2]={1,1};
static u16 last_tick;
volatile u16 walk_scene_tick;
static u8 x[2]={8,112},left[2]={0,1},frame,camera_left;
COMPOSITOR_LINK u8 camera=120;
#if SFA2_PLAYABLE
static InputQueue input_queue;
static u8 work_skips,hud_defer;
static __attribute__((noinline)) void UpdatePalette(void){
#if SAMSHO4_BUILD
    /* SS4 normal battle art leaves color 15 free. Preserve the original
     * life-up green without replacing any fighter or backdrop colors. */
    if(!game_menu&&history_bg[walk_front-61]==0){walk_palette[15]=56;return;}
#endif
    /* The original stage dims without flashing. Its extra dark shade is
     * exclusive to backdrop pixels; fighter/HUD palette entries stay intact. */
    walk_palette[15]=history_bg[walk_front-61]==253?((GetVsyncCounter()&4)?((GetVsyncCounter()&8)?7:245):255):(history_bg[walk_front-61]==1||history_bg[walk_front-61]==254)?SUPER_BG_COLOR:0;
}
#if SAMSHO4_BUILD
void CaptureInput(void){
    if(!walk_ready)return;
#else
static void CaptureInput(void){
#endif
    UpdatePalette();
#if !SAMSHO4_BUILD
    HapticTick();
#endif
#if SFA2_NET
    if(network.phase)return;
#endif
#if SAMSHO4_BUILD
    /* Treat an unavailable controller as neutral. The legacy haptic probe
     * above is disabled in this build because CUzeBox can attach its keyboard
     * dongle to port 2 when it sees the probe. */
    u16 first=ReadJoypad(0),second=ReadJoypad(1);
    if(first==UINT16_MAX)first=0;
    if(second==UINT16_MAX)second=0;
    InputQueuePushPair(&input_queue,GameController(first),GameController(second));
#else
    InputQueuePushPair(&input_queue,GameController(ReadJoypad(0)),GameController(ReadJoypad(1)));
#endif
}
/* HudRow and the state it draws from are shared with ss4_asm.S. */
#if SS4_ASM
#define HUD_LINK
#else
#define HUD_LINK static
#endif
HUD_LINK u16 hud_pending;
static u8 hud_phase;
HUD_LINK u8 hud_sides;
HUD_LINK u8 hud_seconds=255;
HUD_LINK u8 hud_hp[2],hud_wins[2],hud_super[2],hud_flash[2],hud_opponent=255;
HUD_LINK __attribute__((noinline)) u32 BackgroundAddress(u8 id){
    if(id==254)return VS_BG_SLOT;
    if(id==253)return KO_BG_SLOT;
    if(id>=248)return Z_BG_OFFSET+(u32)(id-248)*25600;
#if SAMSHO4_BUILD
    if(id==4||id==5||id==6)return SS4_STORY_SLOT;
    if(id>=7)return WALK_SPRITE_OFFSET+(u32)(id-7)*25600;
    if(id>=2)return SS4_MENU_SLOT+(u32)(id-2)*25600;
#else
    if(id>=2)return SELECT_BG_OFFSET+(u32)(id-2)*25600;
#endif
    return id?SUPER_BG_OFFSET:WALK_BG_OFFSET;
}
/* Effects use rectangular dirty bounds, not another full-height bounds cache. */
typedef struct {s16 x;u8 width,skip,face;s8 top;} EffectSprite;
COMPOSITOR_LINK EffectSprite effects[2];
COMPOSITOR_LINK EffectSprite effect_history[2][2];
COMPOSITOR_LINK u8 dirty_effect[2];
volatile EffectSprite walk_effects[2];
#if SAMSHO4_BUILD
#define ROUND_BANNER_HEIGHT 48
#define SS4_CURSOR_EFFECT 0x80
static u8 DuelSelect(void){return game_menu==1&&game_mode;}
static u8 EffectHeight(const EffectSprite *e){
    return game_menu&&(e->face&SS4_CURSOR_EFFECT)?SS4_CURSOR_HEIGHT:e->face;
}
#else
#define ROUND_BANNER_HEIGHT 24
#define EffectHeight(e) PROJECTILE_HEIGHT
#endif
#define EFFECT_TOP (WALK_FEET-42)
/* Snapshot and update in scanline-sized work units, sharing the compositor row. */
static void GameSnapshot(void){
#if SAMSHO4_BUILD
    if(game_menu&&game_menu!=3){
        u8 selecting=game_menu==1;
        u8 duel=DuelSelect();
        extern u8 ss4_single_battle;
        u8 page=duel?196:game_menu==4?197+ss4_single_battle:192+selecting;
        camera=120;
        super_bg=page-190;
        banner=0;
        for(u8 i=0;i<2;i++){
            effects[i].width=0;
            left[i]=0;
            if(duel){
                u8 identity=FighterIdentity(i);
                u8 marker=i*2+((game_select_slot>>i)&1);
                x[i]=2+i*80;
                frame_ids[i]=0x8800+(i*SS4_SELECT_COUNT+identity)*SS4_DUEL_FRAMES
                             +(walk_scene_tick/8)%SS4_DUEL_FRAMES;
                effects[i]=(EffectSprite){
                    .x=120+(identity%SS4_SELECT_COLUMNS)*SS4_CURSOR_COLUMN+i*SS4_CURSOR_WIDTH,
                    .width=SS4_CURSOR_WIDTH,.face=SS4_CURSOR_EFFECT|marker,
                    .top=SS4_DUEL_GRID_Y+(identity/SS4_SELECT_COLUMNS)*SS4_DUEL_GRID_ROW+5
                };
            }else if(selecting){
                x[i]=SS4_CURSOR_X+(FighterIdentity(i)%SS4_SELECT_COLUMNS)*SS4_CURSOR_COLUMN+i*SS4_CURSOR_WIDTH;
                frame_ids[i]=i&&!game_mode?0x8004:0x8000+i*2+((game_select_slot>>i)&1);
            }else{
                x[i]=18+game_title_choice*52;
                frame_ids[i]=game_menu==2?0x9004+i:0x9100+i;
            }
        }
        if(hud_opponent!=page){
            hud_opponent=page;
            hud_pending=0x003f;
            hud_sides=3;
        }
        return;
    }
#endif
    /* All combat HUDs share one layout. Matchup IDs can exceed the menu
     * discriminator as the roster grows, and are not HUD identities. */
#if SAMSHO4_BUILD
    u8 panel=0;
#else
    u8 versus=game.tick<48?248+(u8)game.tick/16:254;
    u8 menu_page=game_menu==2?FIGHTER_COUNT:game_player;
    u8 panel=game_menu==3?versus:game_menu?192+menu_page:0;
#endif
    u8 refresh=hud_opponent!=panel;
    u8 update_hud=refresh||!hud_defer;
    super_bg=game_super_ko?253:GameSuperPause()!=0;
#if SAMSHO4_BUILD
    banner=GameRoundBanner();
    if(game_menu==3)super_bg=5;
    banner_y=37;
#else
    u8 cue=GameRoundBanner();
    banner_y=game_menu==2?96:game_menu==1?18:52;
    if(cue>=6){banner=cue;banner_slide=0;}
    else if(cue){
        if(cue!=banner)banner_slide=128;
        else if(banner_slide)banner_slide-=16;
        banner=cue;
    }else if((banner==4||banner==5)&&banner_slide<128)banner_slide+=16;
    else banner=0;
#endif
    s16 center=(game.fighter[0].x+game.fighter[1].x)/2-64;
#if SAMSHO4_BUILD
    camera=center<0?0:center>SS4_CAMERA_LIMIT?SS4_CAMERA_LIMIT:center&~1;
#else
    camera=center<0?0:center>240?240:center&~1;
#endif
    for(u8 i=0;i<2;i++){
        x[i]=game.fighter[i].x-camera;left[i]=game.fighter[i].face;
#if SAMSHO4_BUILD
        frame_ids[i]=GamePose(i);
#else
        frame_ids[i]=game_menu?0:GamePose(i);
#endif
#if !SAMSHO4_BUILD
        if(game_menu==1&&!i){
            u16 first=pgm_read_word(&menu_idle_ranges[game_player][0]);
            u8 count=pgm_read_word(&menu_idle_ranges[game_player][1]);
            frame_ids[i]=0x8000| (first+game.tick%count);
        }
#endif
        if(update_hud){
            if(refresh||hud_phase==i){
                if(hud_hp[i]!=game.fighter[i].hp){hud_pending|=0x0007;hud_sides|=1<<i;} /* Life rows 0..2. */
                hud_hp[i]=game.fighter[i].hp;
            }
            if(hud_wins[i]!=game_display_wins[i]){hud_pending|=0x0007;hud_sides|=1<<i;}
            if(refresh||hud_phase==i+2){
                u8 flash=!!(game_meter_flash[i]&4);
                if(hud_super[i]!=game.super[i]||hud_flash[i]!=flash){hud_pending|=0x0030;hud_sides|=1<<i;} /* Meter rows 4..5. */
                hud_super[i]=game.super[i];hud_flash[i]=flash;
            }
            hud_wins[i]=game_display_wins[i];
        }
        Projectile *p=&game.projectile[i];EffectSprite *e=&effects[i];
#if SAMSHO4_BUILD
        s16 px=((p->x>>1)+16-camera-PROJECTILE_WIDTH/2)&~1;
#else
        s16 px=(p->x-camera-PROJECTILE_WIDTH/2)&~1;
#endif
        e->width=0;e->skip=0;e->face=p->face|((walk_presentations&2)?2:0);e->x=0;
#if SAMSHO4_BUILD
        e->face=p->face+2*(6*game.shot_strength[i]+(p->life?p->life-1:0)%6);
        e->top=WALK_FEET-PROJECTILE_HEIGHT;
        const Ss4VisualEffect *visual=&game.visual_effect[i];
        if(p->active!=1&&visual->life&&visual->frame!=SS4_HEAL_FX_TAG){
            px=((s16)visual->x+16-camera-PROJECTILE_WIDTH/2)&~1;
            e->face=visual->frame+((8-visual->life)&6);
            e->top=visual->top;
        }
        u8 effect_width=PROJECTILE_WIDTH,active=p->active==1||(visual->life&&visual->frame!=SS4_HEAL_FX_TAG);
        /* 36 tornado drawings of 768 bytes come first, then the 1024-byte hit effects. */
        selected_fighters[i].projectile=SS4_EFFECT_SLOT+(e->face<36?(u16)e->face*768:(u16)(e->face-9)*1024);
        selected_fighters[i].high_shot_height=16;
        e->face=e->face<36?PROJECTILE_HEIGHT:64;
        Ss4OriginalEffect original=GameOriginalEffect(i);
        if(!game_menu&&p->active!=1&&original.pose!=65535){
            s16 effect_dy=original.dy;
            /* A flagged offset reaches a whole screen: 0..127 is -256..-129, -128..-1 is 128..255. */
            if(original.pose&32768){effect_dy+=effect_dy<0?256:-256;original.pose&=32767;}
            u32 descriptor=Ss4DescriptorAddress(original.pose,original.owner&1);
            /* SS4 omits the SFA2 table-line cache; these bytes are scratch. */
            u8 *art=walk_cache+240;
            AudioRead(descriptor,art,8);
            selected_fighters[i].projectile=(u32)art[0]|((u32)art[1]<<8)|((u32)art[2]<<16);
            effect_width=art[3];e->face=art[4];
            selected_fighters[i].high_shot_height=effect_width/2;
            u8 owner=original.owner&1,flip=(original.owner&128)?!!(original.owner&64):game.fighter[owner].face,flags=art[7];
            selected_fighters[i].projectile+=(owner?SS4_GRAPHICS_DELTA:0)+
                ((flip^!!(flags&8))?(u16)(flags&16?3:selected_fighters[i].high_shot_height)*e->face:0);
            if(flags&16)selected_fighters[i].projectile|=0x80000000UL;
            px=(game.fighter[owner].x+16+(flip?-original.dx:original.dx)-camera-effect_width/2)&~1;
            s16 top=(s16)WALK_FEET+effect_dy-((original.owner&128)?0:game.fighter[owner].lift);
            active=top>=-128&&top<=127;
            e->top=active?top:0;
        }
#else
        if(SFA2_FULL_ROSTER&&FighterIdentity(i)==17&&game.shot_strength[i]>=3)e->face|=4;
        e->top=game_menu?0:WALK_FEET-8-((uint16_t)GameShotHeight(i)*5+3)/7;
#endif
        if(!game_menu&&
#if SAMSHO4_BUILD
           active&&px<160&&px>-(s16)effect_width){
#else
           p->active&&px<160&&px>-(s16)PROJECTILE_WIDTH){
#endif
            if(px<0){e->skip=-px;px=0;}
            e->width=
#if SAMSHO4_BUILD
                effect_width
#else
                PROJECTILE_WIDTH
#endif
                -e->skip;
            if(px+e->width>160)e->width=160-px;
            e->x=camera+px;
        }
    }
#if !SAMSHO4_BUILD
    if(game_menu){
        super_bg=game_menu==3?versus:2+menu_page;camera=120;x[0]=94;left[0]=0;
        effects[0].width=effects[1].width=0;
        if(game_menu==1){frame_ids[1]=0x8000|MENU_CURSOR_FIRST|0;frame_ids[1]+=!!(game.tick&16);left[1]=0;}
    }
#endif
    if(update_hud){
        if(hud_seconds!=game_seconds){hud_seconds=game_seconds;hud_pending|=0x001f;hud_sides=3;}
        if(hud_opponent!=panel){hud_opponent=panel;hud_pending=0x003f;hud_sides=3;}
        hud_phase=(hud_phase+1)&3;
    }
    frame=game.tick&31;
}
#if SS4_ASM
void HudRow(void); /* ss4_asm.S */
#else
static void HudPixel(u8 x,u8 color){
    if(x&1)row[x/2]=(row[x/2]&0xf0)|color;
    else row[x/2]=(row[x/2]&15)|(color<<4);
}
static void HudRow(void){
    u8 first=hud_sides==2,last=hud_sides==1?1:2;
    u8 y=0;u16 bit=1;while(!(hud_pending&bit)){bit<<=1;y++;}
    hud_pending&=~bit;
    if(!hud_pending)hud_sides=0;
    if(hud_opponent>=192){
        AudioRead(BackgroundAddress(hud_opponent>=248?hud_opponent:hud_opponent-190)+(u16)y*200+60,row,80);
        AudioWrite(0,WALK_HUD_OFFSET+(u16)y*80,row,80);return;
    }
    for(u8 i=first;i<last;i++){
        memset(row+i*40,HUD_DARK*17,40);
        u8 x=i?94:4;
        u8 value=y<3?G_MAX_HP-hud_hp[i]:hud_super[i];
        u8 filled=(u16)value*62/(y<3?G_MAX_HP:G_MAX_SUPER);
        if(y<3||y==4||y==5)for(u8 j=0;j<62;j++){
            u8 distance=i?61-j:j,color;
            color=y<3?(distance<filled?HUD_LIFE:HUD_LIGHT):
#if !SAMSHO4_BUILD
                j==20||j==41?HUD_DARK:
#endif
                distance<filled&&!hud_flash[i]?HUD_LIFE:HUD_LIGHT;
            HudPixel(x+j,color);
        }
        if(y<3||y==4||y==5){HudPixel(x-1,y<3?HUD_LIGHT:HUD_LIFE);HudPixel(x+62,y<3?HUD_LIGHT:HUD_LIFE);}
        if(y<3)for(u8 mark=0;mark<2;mark++)HudPixel(i?87-mark*3:69+mark*3,hud_wins[i]>mark?HUD_LIFE:HUD_DARK);
    }
    if(y<5){
        static const u16 digits[10] PROGMEM={0x7b6f,0x2492,0x73e7,0x73cf,0x5bc9,0x79cf,0x79ef,0x7249,0x7bef,0x7bcf};
        for(u8 i=first;i<last;i++){
            u16 bits=pgm_read_word(digits+(i?hud_seconds%10:hud_seconds/10));
            for(u8 j=0;j<3;j++)HudPixel(76+i*4+j,(bits&(1<<(14-y*3-j)))?HUD_LIGHT:HUD_DARK);
        }
    }
    AudioWrite(0,WALK_HUD_OFFSET+(u16)y*80+first*40,row+first*40,(last-first)*40);
}
#endif

#endif
static u16 VideoTick(void){
    u16 tick;
    /* Retry if the kernel updates the counter between the AVR's byte loads. */
    do{tick=GetVsyncCounter();}while(tick!=GetVsyncCounter());
    return tick;
}

static void Read(u32 address,void *dst,u16 n){
    AudioRead(address,dst,n);
}
#include "intro_stream.h"
static u32 boot_loaded;
static u8 BootCopy(u8 first,u8 last,u32 hidden){
    for(u8 i=first;i<last;i++){
        u32 bank[3];Read(BOOT_PLAN_SLOT+(u16)i*12,bank,12);
        if(hidden>=bank[2]){hidden-=bank[2];continue;}
        u8 result=CopyDiskBank(bank[0]+hidden,bank[1]+hidden,bank[2]-hidden);
        if(result)return result;hidden=0;
    }
    return 0;
}
extern u8 *disk_cache;extern u32 disk_cache_lba;
static __attribute__((noinline)) u8 Load(void){
    EmulatorHint(EMU_HINT_SPEED, 1);
    walk_load_count++;
    /* CopyDiskBank's sector buffer also caches one sector for the disk reader. */
    disk_cache=(u8 *)bounds[2];disk_cache_lba=~0UL;
    FATFS *fs=(FATFS *)walk_cache;
    u8 *buffer=walk_cache+sizeof(FATFS);
    UINT got;u32 address=0;
    if(pf_mount(fs)!=FR_OK)return 1;
    walk_spi_banks=SpiRamInitGetSize();
    if(walk_spi_banks<64)return 2;
    if(pf_open(GAME_ROM_NAME)!=FR_OK)return 3;
    if(fs->fsize!=61952UL+ARCHIVE_BYTES)return 4;
    u8 result=CopyDiskBank(ARCHIVE_AUDIO_DIRECTORY,AUDIO_DIRECTORY_SLOT,AUDIO_DIRECTORY_BYTES);
    /* The effects bank must be present even when the movie is skipped. */
    if(!result)result=BootCopy(0,5,0);
#if SAMSHO4_BUILD
    if(!result)result=BootCopy(SS4_MENU_BOOT_INDEX,BOOT_PLAN_COUNT,0);
#endif
    disk_cache=0; /* The intro uses the bounds buffers. */
    EmulatorHint(EMU_HINT_SPEED, 0); /* Intro playback and streaming keep real-time pacing. */
    if(!result&&game_campaign){
        result=IntroPlay();boot_loaded=intro.resident;
        if(result){AudioStop();walk_ready=0;return result;}
    }
    walk_load_bytes=0;
    if(result)return result;
    loaded_menu=2;
    return 0;
}
#if SAMSHO4_BUILD
static void StartSelectedMatch(void){
    u16 first=game.previous[0],second=game.previous[1];
    camera_y=0;
    game_select_slot=0;
    GameStartFight();
    game.previous[0]=first;game.previous[1]=game_mode?second:0;
}
#endif
/* Simulation advances by elapsed video ticks only at scene boundaries.
 * Rendering owns a frozen snapshot until Present; no pose can change mid-row. */
static void Advance(void){
#if SFA2_PLAYABLE
    /* Bound this batch to samples already published when composition starts.
     * Later ISR samples wait for the next snapshot; never reuse a newer input
     * for an older simulation tick. Indices are atomic AVR byte accesses. */
    u8 stop=input_queue.head;
#if SFA2_NET
    if(network.phase){
        NetworkPoll();
#if SFA2_ROLLBACK
        if(network.phase==NET_REPAIR)NetworkRepair();
#endif
        if(network.phase==UMP_FAILED){
#if SAMSHO4_BUILD
            /* The peer can finish its END transaction while our next exchange is in flight. */
            if(network.error!=9)NetworkError();
            else AudioStop();
#else
            NetworkError();
#endif
            NetworkClose();GameOpenTitle();loaded_menu=255;
            memset(&input_queue,0,sizeof input_queue);
            LoadSelectedAssets();GameSnapshot();return;
        }else if(network.phase!=UMP_RUN){GameSnapshot();return;}
        stop=input_queue.tail+1;
    }
#endif
    u8 late=(u8)(stop-input_queue.tail)>1;
    hud_defer=input_queue.tail!=stop;
    while(input_queue.tail!=stop){
        game_cpu_defer=0;
        if(!game_menu&&!game_prefight&&!game.round_delay)
            game_cpu_defer=FrameBudgetDefer(&work_skips,late);
        else work_skips=0;
        /* One mandatory refresh anywhere in the batch also refreshes the HUD.
         * Keep its cached values/phase unchanged when postponing a snapshot. */
        if(!game_cpu_defer)hud_defer=0;
        u16 second=input_queue.second[input_queue.tail&(INPUT_QUEUE_SIZE-1)];
        u16 player=InputQueuePop(&input_queue);
#if SFA2_NET
        if(network.phase){
#if !SFA2_ROLLBACK
            const u8 *pads=un_uart.serial.rx.data+3;
            player=pads[0]|(u16)pads[1]<<8;second=pads[2]|(u16)pads[3]<<8;
            game_net_hold=128|((player|second)>>12);
            player&=0x0fff;second&=0x0fff;
#endif
        }else if(game_menu==2 && game_title_choice==2 &&
#if SAMSHO4_BUILD
                 (((player&~game.previous[0])|(second&~game.previous[1]))&(G_START|G_X))){
#else
                 (player&~game.previous[0]&(G_START|G_A|G_B))){
#endif
            NetworkJoin();LoadSelectedAssets();game_gui_sound=2;AudioGameEvents();NetworkNext();GameSnapshot();return;
        }
#endif
#if SFA2_NET && SFA2_ROLLBACK
        if(network.phase){
            NetworkStep(un_uart.serial.rx.data+3);
            /* Menus/round transitions commit before any asset or audio change. */
            if(game_menu||game_prefight||game.round_delay||game_pause)NetworkSettle();
            if(network.phase==UMP_FAILED)break;
        }else
#endif
        GameTickPair(player,second);
#if SAMSHO4_BUILD
        static u8 loaded_story=255;
        extern u8 ss4_single_battle;
        if((game_menu&&game_menu<3&&loaded_stage!=255
#if SFA2_NET
            &&(!network.phase||game_menu==1)
#endif
           )||(game_menu>=3&&(loaded_menu!=game_menu||(game_menu==3&&loaded_story!=ss4_single_battle)))||
           (!game_menu&&(loaded_fighters[0]!=FighterIdentity(0)||loaded_fighters[1]!=FighterIdentity(1)||
                         loaded_stage!=FighterIdentity(1)))){
#else
        if((game_menu==2&&loaded_menu!=2)||(game_menu==1&&loaded_menu!=1)||((game_menu==0||game_menu==3)&&(loaded_fighters[0]!=FighterIdentity(0)||loaded_fighters[1]!=FighterIdentity(1)||loaded_stage!=FighterIdentity(1)||(game_menu==3&&loaded_versus!=game_player*FIGHTER_COUNT+FighterIdentity(1))))){
#endif
            LoadSelectedAssets();stop=input_queue.head;
        }
#if SAMSHO4_BUILD
        else if(!game_menu&&game_select_slot==3)StartSelectedMatch();
        loaded_menu=game_menu;
        loaded_story=ss4_single_battle;
#endif
        if(loaded_music!=DesiredMusic()){
            AudioStop();SelectMusic();
#if SAMSHO4_BUILD && SFA2_NET
            if(!network.phase||game_menu!=2)
#endif
                AudioStart();
        }
          __asm__ __volatile__(".global audio_events_begin\naudio_events_begin:" ::: "memory");
          AudioGameEvents();AudioRefill();walk_scene_tick++;
#if SFA2_NET
        if(network.phase){
            if(game_menu==2){
#if SAMSHO4_BUILD
                AudioStop();
#endif
                NetworkFence(UM_END,0);
                NetworkClose();
#if SAMSHO4_BUILD
                if(loaded_stage!=255)LoadSelectedAssets();
                else AudioStart();
#endif
                memset(&input_queue,0,sizeof input_queue);
            }else {
                /* Distinct debugger checkpoint before the TX-drain loop. */
                __asm__ __volatile__(".global network_step_done\nnetwork_step_done:\nnop" ::: "memory");
                /* Finish any in-flight retry before reusing its request.
                 * No RX parsing while RUN is held. Do not repeat GameTick. */
                while(!NetworkNext() && network.phase!=UMP_FAILED)NetworkPoll();
                /* Queue the closing delimiter before rendering can delay TX. */
                while(un_uart.serial.length && network.phase!=UMP_FAILED)NetworkPoll();
            }
            break;
        }
#endif
    }
    GameSnapshot();
#else
    u16 now=VideoTick(),elapsed=(u16)(now-last_tick);
    last_tick=now;
    while(elapsed--){
        for(u8 i=0;i<2;i++){
            FrameDescriptor d;LoadFrameDescriptor(frame_ids[i],&d);
            s8 dx=d.move_x;
            x[i]+=left[i]?-dx:dx;
            if(x[i]==0)left[i]=0;
            if(x[i]==128)left[i]=1;
            if(!--remaining[i]){
                frame_ids[i]=d.next;LoadFrameDescriptor(frame_ids[i],&d);
                remaining[i]=d.duration;
            }
        }
        camera+=camera_left?-2:2;
        if(camera==0)camera_left=0;
        if(camera==240)camera_left=1;
        frame=(frame+1)&31;
        walk_scene_tick++;
    }
#endif
}
static u8 ActorPriority(u8 i){
    Fighter *f=&game.fighter[i];
    if(f->lift)return 3;
    if(f->state==G_DOWNED||(f->state==G_KO&&game.reaction[i].phase==5))return 0;
    if((f->state>=G_CROUCH&&f->state<=G_CROUCH_BLOCK)||f->state==G_RISE)return 1;
    return 2;
}
static u8 TakingHit(u8 i){
    u8 s=game.fighter[i].state;
    return s==G_HIT||s==G_FALL||(s==G_KO&&game.reaction[i].phase!=5);
}
COMPOSITOR_LINK u8 dirty_top,dirty_bottom;
static void DamageRows(s8 y,u8 height){
    if(!height)return;
    s16 bottom=(s16)y+height,top=y;
    if(top<WALK_TOP)top=WALK_TOP;
    if(bottom>WALK_BOTTOM)bottom=WALK_BOTTOM;
    if(bottom<=top)return;
    if(top<dirty_top)dirty_top=top;
    if(bottom>dirty_bottom)dirty_bottom=bottom;
}
#if SAMSHO4_BUILD
static u8 Samsho4Cursor(u8 i){return !i&&(game_menu==1||game_menu==2);}
#if SS4_ASM
void Ss4Bounds(u8 owner,u16 index,u8 height,u8 flip); /* ss4_asm.S */
#else
static __attribute__((noinline)) void Ss4Bounds(u8 owner,u16 index,u8 height,u8 flip){
    u32 address=WALK_BOUNDS_OFFSET+(owner?SS4_BOUNDS_STRIDE:0)+(u32)index*2;
    if(flip){Read(address,row,2);address+=(u16)row[0]|((u16)row[1]<<8);}
    else address+=2;
    u8 y=0;
    while(y<height){
        Read(address,row,32);address+=32;
        for(u8 offset=0;offset<32&&y<height;offset+=2){
            u16 value=row[offset]|((u16)row[offset+1]<<8);
            u8 left=(value&127)*2,right=(value>>6)&254,count=1+(value>>14);
            while(count--&&y<height){bounds[2][owner][y][0]=left;bounds[2][owner][y++][1]=right;}
        }
    }
}
#endif
#endif
static void Poses(void){
    /* The background is frozen with the scene, not selected per dirty span. */
    scene_background=BackgroundAddress(super_bg);
    dirty_top=WALK_BOTTOM;dirty_bottom=WALK_TOP;
    base_scroll=RowCamera(camera,WALK_TOP);
    old_base_scroll=RowCamera(history_camera[back-61],WALK_TOP);
    /* Lower poses go behind higher ones; equal priorities keep slot order. */
    walk_first_actor=ActorPriority(0)>ActorPriority(1);
    if(TakingHit(0)!=TakingHit(1))walk_first_actor=TakingHit(1);
    for(u8 i=0;i<2;i++){
        FrameDescriptor *d=&frame_cache[i];
        if(cached_ids[i]!=frame_ids[i]){
#if SAMSHO4_BUILD
            if(game_menu&&game_menu!=3){
                memset(d,0,sizeof *d);
                if(DuelSelect()){
                    u32 address=WALK_SPRITE_OFFSET+(u32)(u8)frame_ids[i]*(SS4_DUEL_WIDTH/2*SS4_DUEL_HEIGHT);
                    d->graphics[0]=address;d->graphics[1]=address>>8;d->graphics[2]=address>>16;
                    d->width=SS4_DUEL_WIDTH;d->height=SS4_DUEL_HEIGHT;
                }else if(Samsho4Cursor(i)){
                    u32 address=SS4_CURSOR_SLOT+(u8)frame_ids[i]*(SS4_CURSOR_WIDTH/2*SS4_CURSOR_HEIGHT);
                    d->graphics[0]=address;d->graphics[1]=address>>8;d->graphics[2]=address>>16;
                    d->width=SS4_CURSOR_WIDTH;d->height=SS4_CURSOR_HEIGHT;
                }
            }else AudioRead(Ss4DescriptorAddress(frame_ids[i],i),d,sizeof *d);
#else
            if(game_menu==1)Read(MENU_IDLE_SLOT+(u32)(frame_ids[i]&0x7fff)*14,d,14);
            else if(game_menu)memset(d,0,sizeof *d);
            else LoadFrameDescriptor(frame_ids[i],d);
#endif
            cached_ids[i]=frame_ids[i];
        }
    }
#if SAMSHO4_BUILD
    s16 target_y=0;
    if(!game_menu&&!game.round_delay)for(u8 i=0;i<2;i++)if(game.fighter[i].lift&&frame_cache[i].height){
        s16 top=(s16)WALK_FEET-frame_cache[i].height+frame_cache[i].draw_y-game.fighter[i].lift;
        s16 offset=WALK_TOP+4-top;
        if(offset>target_y)target_y=offset;
    }
    if(target_y>192)target_y=192;
    if(game_menu)camera_y=0;
    else if(target_y>=camera_y)camera_y=target_y;
    else camera_y=(camera_y+target_y)/2;
#endif
    for(u8 i=0;i<2;i++){
        FrameDescriptor *d=&frame_cache[i];
        Actor *a=&actors[i];
        actions[i]=d->flags&7;
        u8 flip=actions[i]==0?left[i]:x[i]>x[1-i];
#if SFA2_PLAYABLE
        flip=left[i];actions[i]=game.fighter[i].state;
#endif
        a->width=d->width;a->height=d->height;
        a->address=(u32)d->graphics[0]|((u32)d->graphics[1]<<8)|((u32)d->graphics[2]<<16);
#if SAMSHO4_BUILD
        u8 graphics_flip=flip^!!(d->flags&8);
#else
        u8 graphics_flip=flip;
#endif
#if SAMSHO4_BUILD
        /* Single-facing drawings: the compositor mirrors each row (bit 30). */
        u8 stored_flip=graphics_flip;
        if(d->flags&64){if(graphics_flip)a->address|=0x40000000UL;stored_flip=0;}
        if(d->flags&16){
            if(stored_flip)a->address+=(u16)a->height*3;
            a->address|=0x80000000UL;
        }else if(stored_flip)a->address+=(u16)(a->width/2)*a->height;
#else
        if(graphics_flip)a->address+=(u16)(a->width/2)*a->height;
#endif
        /* Slot 1 holds normal colors, or alternate colors for a mirror match. */
        if(i&&game_menu!=1)a->address+=
#if SAMSHO4_BUILD
            SS4_GRAPHICS_DELTA;
#else
            ALTERNATE_GRAPHICS_DELTA;
#endif
#if SAMSHO4_BUILD
        u16 bounds_index=d->bounds_index;
        u8 bounds_flip=graphics_flip^!!(d->flags&32);
#else
        u16 bounds_index=d->bounds_index+(graphics_flip?((a->height+7)>>3):0);
#endif
        walk_vertical_flip[i]=game.fighter[i].state==G_THROWN&&game.fighter[i].hit_done;
#if SAMSHO4_BUILD
        if(game_menu&&game_menu!=3)walk_vertical_flip[i]=0;
#endif
        /* Include order in both buffer histories: an order-only change must
         * repaint overlapping pixels even when neither pose has moved. */
#if SAMSHO4_BUILD
        /* Each loaded fighter has fewer than 16384 consecutive pose IDs.
         * Assets reload invalidates both histories, so their low 14 bits are
         * unique for this lane. SS4 death rotations are already in the art. */
        u16 graphics_id=((frame_ids[i]&0x3fff)<<1)|flip|(walk_first_actor?0x8000:0);
#else
        u16 graphics_id=(frame_ids[i]<<1)|flip|(walk_first_actor?0x4000:0)|(walk_vertical_flip[i]?0x8000:0);
#endif
#if SAMSHO4_BUILD
        if(game_menu&&game_menu!=3)graphics_id=0x2000|(frame_ids[i]&0x1fff);
#endif
        if(bounds_ids[i]!=graphics_id){
#if SAMSHO4_BUILD
            if(DuelSelect()||Samsho4Cursor(i)){
                for(u8 y=0;y<a->height;y++){
                    bounds[2][i][y][0]=0;
                    bounds[2][i][y][1]=a->width;
                }
            }else if(a->height)Ss4Bounds(i,bounds_index,a->height,bounds_flip);
#else
            if(a->height)Read((game_menu==1?MENU_IDLE_BOUNDS:WALK_BOUNDS_OFFSET)+(u32)bounds_index*16,bounds[2][i],(u16)a->height*2);
#endif
            if(walk_vertical_flip[i])for(u8 y=0;y<a->height/2;y++)for(u8 edge=0;edge<2;edge++){
                u8 swap=bounds[2][i][y][edge];bounds[2][i][y][edge]=bounds[2][i][a->height-1-y][edge];bounds[2][i][a->height-1-y][edge]=swap;
            }
            bounds_ids[i]=graphics_id;
        }
        s16 px=(s16)x[i]+16-a->width/2+(flip?-d->draw_x:d->draw_x);
#if SAMSHO4_BUILD
        if(game.fighter[i].state==SS4_G_EXECUTE){
            s8 offset=game.fighter[i].air_attack;
            px+=flip?-offset:offset;
        }
#endif
        if(px<0)px=0;
        if(px>160-a->width)px=160-a->width;
        a->x=px&~1;
        /* SNES upside-down pieces use a -128-source-pixel origin bias.
         * Reflect the artwork about that pivot, not about the floor. */
#if SAMSHO4_BUILD
        s16 top=(s16)WALK_FEET-a->height+d->draw_y-game.fighter[i].lift+camera_y;
        if(top<-128||top>127){a->height=0;top=0;}
        a->y=top;
#else
        a->y=walk_vertical_flip[i]?WALK_FEET-8-WALK_HEIGHT*5/7-d->draw_y:WALK_FEET-a->height+d->draw_y;
#if SFA2_PLAYABLE
        a->y-=game.fighter[i].lift;
#endif
#endif
#if SFA2_PLAYABLE
        if(game.fighter[i].state==G_THROWN)a->y+=game.fighter[i].air_attack;
        /* Original throw offsets can push pixels beneath the ground/HUD.
         * Clip those rows without moving the victim or changing physics.
         * For flipped art, advance the source so the visible top stays fixed. */
        if(game.fighter[i].state==G_THROWN&&(s16)a->y+a->height>WALK_FEET+4){
            u8 height=a->y<WALK_FEET+4?WALK_FEET+4-a->y:0;
            if(walk_vertical_flip[i])a->address+=(u16)(a->height-height)*(a->width/2);
            a->height=height;
        }
        /* Sagat's native resting pose extends behind the original bottom HUD.
         * Preserve its origin and viewport clipping instead of lifting the
         * entire body above the floor. Other fighters retain existing bounds. */
        if(
#if !SAMSHO4_BUILD
           FighterIdentity(i)!=2&&
#endif
           ((game.fighter[i].state==G_KO&&game.reaction[i].phase==5
#if SAMSHO4_BUILD
             &&!game.fighter[i].air_attack
#endif
            )||
            (game.fighter[i].state==G_DOWNED&&game.reaction[i].phase==1)))
            if(a->y+a->height>WALK_FEET
#if SAMSHO4_BUILD
               +camera_y
#endif
              )a->y=WALK_FEET-a->height
#if SAMSHO4_BUILD
                     +camera_y
#endif
                     ;
#if SAMSHO4_BUILD
        if(game_menu&&game_menu!=3){
            a->x=x[i];
            a->height=d->height;
            a->y=DuelSelect()?SS4_DUEL_TOP:
                game_menu==2?111:SS4_CURSOR_Y+(FighterIdentity(i)/SS4_SELECT_COLUMNS)*SS4_CURSOR_ROW;
        }
#else
        if(game_menu){
            if(game_menu>=2)a->width=a->height=0;
            else if(i){
#if SFA2_FULL_ROSTER
                u8 cell=game_player,columns=6;
#else
                u8 cell=game_player,columns=5;if(cell==15)cell=14;
#endif
                a->x=4+(cell%columns)*14;a->y=88+(cell/columns)*13;
            }
            else a->y+=116-WALK_FEET;
        }
#endif
#endif
        current[i].x=camera+a->x;current[i].y=a->y;
        current[i].width=a->width;current[i].height=a->height;
        /* Compare with the actual contents of this back buffer, not the front.
         * Changed spans still composite every intersecting actor/effect. */
        dirty_actor[i]=history_camera[back-61]!=camera||
            history_graphics[back-61][i]!=graphics_id||
            memcmp(&history[back-61][i],&current[i],sizeof(Rect));
        if(dirty_actor[i]){
            DamageRows(current[i].y,current[i].height);
            DamageRows(history[back-61][i].y,history[back-61][i].height);
        }
#if SFA2_PLAYABLE
#if SAMSHO4_BUILD
        if(!game_menu&&effects[i].width){
            s16 top=(s16)effects[i].top+camera_y;
            if(top>127||top+EffectHeight(&effects[i])<=WALK_TOP)effects[i].width=0;
            else effects[i].top=top;
        }
#endif
        dirty_effect[i]=
#if SAMSHO4_BUILD
            effects[i].width||
#endif
            history_camera[back-61]!=camera||
            memcmp(&effect_history[back-61][i],&effects[i],sizeof(EffectSprite));
        if(dirty_effect[i]){
            if(effects[i].width)DamageRows(effects[i].top,EffectHeight(&effects[i]));
            if(effect_history[back-61][i].width)DamageRows(effect_history[back-61][i].top,EffectHeight(&effect_history[back-61][i]));
        }
#endif
    }
    banner_dirty=history_banner[back-61]!=banner||
#if !SAMSHO4_BUILD
        history_slide[back-61]!=banner_slide||
#endif
        (history_banner[back-61]&&history_camera[back-61]!=camera);
    if(banner_dirty)DamageRows(banner_y,ROUND_BANNER_HEIGHT);
    if(history_bg[back-61]!=super_bg
#if SAMSHO4_BUILD
       ||camera_y||history_camera_y[back-61]!=camera_y
#endif
      ){dirty_top=WALK_TOP;dirty_bottom=WALK_BOTTOM;}
}
#if SFA2_ASM_SPAN || SFA2_ASM_ROW
/* compositor.s uses these packed layouts and the selected-bank scratch area. */
typedef char SpanRectABI[sizeof(Rect)==5?1:-1];
typedef char SpanActorABI[sizeof(Actor)==8?1:-1];
typedef char SpanEffectABI[sizeof(EffectSprite)==6?1:-1];
typedef char SpanSelectedABI[sizeof(SelectedFighter)==18&&__builtin_offsetof(SelectedFighter,projectile)==12?1:-1];
#endif
#if SFA2_ASM_SPAN
extern void Span(u8 start,u8 end);
#else
static s16 BannerX(u8 slide){return camera+row_shift+32+((line&1)?(s16)slide:-(s16)slide);}
ROW_LINK void __attribute__((optimize("O2"))) Span(u8 start,u8 end){
    /* All damage edges and origins are pixel-pair aligned. The 400-pixel
     * world fits in 200 packed bytes, so clipping/address deltas fit in u8. */
    u8 bytes=end-start;
    u16 offset=(u16)line*200+start;
#ifdef SS4_STAGE_HEADROOM
    /* Above the resting view the camera shows the stage's headroom rows. */
    u32 background=scene_background;
    u8 row_index=line-camera_y;
    if(line<camera_y){background=SS4_HEADROOM_SLOT;row_index+=SS4_STAGE_HEADROOM;}
    /* Black above the headroom rows, on the highest leaps. */
    if(line+SS4_STAGE_HEADROOM<camera_y)memset(row,0x11,bytes);
    else Read(background+(u16)row_index*200+start,row,bytes);
#else
    u16 background_offset=offset;
#if SAMSHO4_BUILD
    background_offset=(u16)(line>camera_y?line-camera_y:0)*200+start;
#endif
#if SAMSHO4_BUILD
    if(line<camera_y)memset(row,0x11,bytes);
    else
#endif
    Read(scene_background+background_offset,row,bytes);
#endif
    for(u8 layer=0;layer<2;layer++){
        u8 i=layer^walk_first_actor;
        Rect *r=&current[i];Actor *a=&actors[i];
        /* Rows/poses are at most 128 pixels tall; wrapped negative offsets
         * are outside the pose. Reuse this offset for bounds and graphics. */
        u8 sprite_y=line-r->y;
        if(sprite_y>=r->height)continue;
        u8 origin=(r->x+row_shift)/2;
        u8 sprite_left=origin,sprite_right=origin+r->width/2;
#if WALK_HEIGHT == 128
        u8 *edge=bounds[2][i][sprite_y];
        if(edge[0]==edge[1])continue;
        sprite_left=origin+edge[0]/2;sprite_right=origin+edge[1]/2;
#endif
        u8 left=sprite_left>start?sprite_left:start;
        u8 right=sprite_right;if(right>end)right=end;
        if(right<=left)continue;
        u8 n=right-left;
        if(walk_vertical_flip[i])sprite_y=a->height-1-sprite_y;
        u32 address=a->address;
#if SAMSHO4_BUILD
        if(address&0x80000000UL){
            u32 relative=0;Read(address+(u16)sprite_y*3,&relative,3);
            address=(address+relative)&0xffffffUL;
        }else
#endif
        address+=(u16)sprite_y*(a->width/2);
        address+=(u8)(left-origin);
        AudioBlit(address,row+(u8)(left-start),n);
    }
#if SFA2_PLAYABLE
    {
        for(u8 i=0;i<2;i++){
            EffectSprite *e=&effects[i];
            if(!e->width||line<e->top||line>=e->top+EffectHeight(e))continue;
            u8 x=(e->x+row_shift)/2,right=x+e->width/2;
            u8 left=x>start?x:start;if(right>end)right=end;
            if(right<=left)continue;
#if SAMSHO4_BUILD
            u32 address;
            if(game_menu&&(e->face&SS4_CURSOR_EFFECT))
                address=SS4_CURSOR_SLOT+(e->face&3)*(SS4_CURSOR_WIDTH/2*SS4_CURSOR_HEIGHT)
                        +(line-e->top)*(SS4_CURSOR_WIDTH/2)+(u8)(left-x);
            else {
                address=selected_fighters[i].projectile;
                if(address&0x80000000UL){
                    u32 relative=0;Read(address+(u16)(line-e->top)*3,&relative,3);
                    address=(address+relative)&0xffffffUL;
                }else address+=(u16)(line-e->top)*selected_fighters[i].high_shot_height;
                address+=(u8)(left-x)+e->skip/2;
            }
#else
            u32 address=selected_fighters[i].projectile+(u16)(e->face&7)*192+(u16)(line-e->top)*12+(u8)(left-x)+e->skip/2;
#endif
            AudioBlit(address,row+(u8)(left-start),right-left);
        }
    }
#endif
    if(banner&&(u8)(line-banner_y)<ROUND_BANNER_HEIGHT){
        u16 first=(u16)start*2,last=(u16)end*2;
        u16 view=camera+row_shift;
        if(first<view)first=view;
        if(last>view+160)last=view+160;
        s16 x=BannerX(banner_slide);
        s16 right=x+96,left=x>(s16)first?x:first;
        if(right>(s16)last)right=last;
        if(right>left)AudioBlit(BANNER_OFFSET+(u16)(banner-1)*48*ROUND_BANNER_HEIGHT+(u16)(line-banner_y)*48+(left-x)/2,row+(left-(u16)start*2)/2,(right-left)/2);
    }
    AudioWrite(back,offset,row,bytes);
}
#endif
#if SFA2_ASM_ROW
extern void Row(void);
#else
static void Row(void){
    /* Retain the full raster; unchanged rows already exist in this buffer. */
    if(line<dirty_top)line=dirty_top;
    if(line>=dirty_bottom){line=WALK_BOTTOM;return;}
    /* Original pose origins can place pixels below the nominal feet line.
     * Process the full playfield so these rows are drawn and restored too. */
    row_shift=(s16)(line<=WALK_FLOOR_START?base_scroll:RowCamera(camera,line))-camera;
    /* Replace both complete buffer histories on a background switch. Split
     * each row into bounded SPI work units, including offscreen stage pixels. */
    if(history_bg[back-61]!=super_bg
#if SAMSHO4_BUILD
       ||camera_y||history_camera_y[back-61]!=camera_y
#endif
      ){
#if SAMSHO4_BUILD
        if(camera_y){u8 start=(camera+row_shift)/2;Span(start,start+80);line++;return;}
#endif
        if(super_bg>=2
#if SAMSHO4_BUILD
           &&super_bg!=5
#endif
          ){Span(60,140);line++;return;}
        u8 start=repaint_part*100;
        Span(start,start+100);
        if(++repaint_part==2){line++;repaint_part=0;}
        return;
    }
    u8 old_camera=history_camera[back-61];
    s16 old_shift=(s16)(line<=WALK_FLOOR_START?old_base_scroll:RowCamera(old_camera,line))-old_camera;

    u8 lo[2],hi[2];
    for(u8 i=0;i<2;i++){
        Rect *old=&history[back-61][i],*now=&current[i];
        lo[i]=200;hi[i]=0;
        if(!dirty_actor[i])continue;
        u8 dy=line-now->y;
        if(dy<now->height){
#if WALK_HEIGHT == 128
            u8 *edge=bounds[2][i][dy];
            if(edge[0]!=edge[1]){u8 origin=(now->x+row_shift)/2;lo[i]=origin+edge[0]/2;hi[i]=origin+edge[1]/2;}
#else
            lo[i]=(now->x+row_shift)/2;hi[i]=lo[i]+now->width/2;
#endif
        }
        dy=line-old->y;
        if(old->width&&dy<old->height){
#if WALK_HEIGHT == 128
            u8 *edge=bounds[back-61][i][dy];
            if(edge[0]!=edge[1]){
                u8 origin=(old->x+old_shift)/2,left=origin+edge[0]/2,right=origin+edge[1]/2;
                if(left<lo[i])lo[i]=left;
                if(right>hi[i])hi[i]=right;
            }
#else
            u8 left=(old->x+old_shift)/2,right=left+old->width/2;
            if(left<lo[i])lo[i]=left;
            if(right>hi[i])hi[i]=right;
#endif
        }
    }
#if SFA2_PLAYABLE
    {
        for(u8 i=0;i<2;i++){
            EffectSprite *now=&effects[i],*old=&effect_history[back-61][i];
            if(!dirty_effect[i])continue;
            if(now->width&&line>=now->top&&line<now->top+EffectHeight(now)){
                u8 x=(now->x+row_shift)/2;
                if(x<lo[i])lo[i]=x;
                u8 right=x+now->width/2;if(right>hi[i])hi[i]=right;
            }
            if(old->width&&line>=old->top&&line<old->top+EffectHeight(old)){
                u8 x=(old->x+old_shift)/2;
                if(x<lo[i])lo[i]=x;
                u8 right=x+old->width/2;if(right>hi[i])hi[i]=right;
            }
        }
    }
#endif
    /* Sliding alternating rows affect only the 160x24 announcement band.
     * damage in the normal actor spans rather than repainting the stage. */
    if(banner_dirty&&(u8)(line-banner_y)<ROUND_BANNER_HEIGHT){
        u8 x=(camera+row_shift)/2,old_x=(old_camera+old_shift)/2;
        u8 left=x<old_x?x:old_x,right=(x>old_x?x:old_x)+80;
        if(left<lo[0])lo[0]=left;
        if(right>hi[0])hi[0]=right;
    }
    /* A gap of at most four packed bytes costs less than another background
     * read/write pair and compositor setup. Restore and composite the gap too. */
    if(hi[0]>lo[0]&&hi[1]>lo[1]&&lo[0]<=hi[1]+4&&lo[1]<=hi[0]+4){
        Span(lo[0]<lo[1]?lo[0]:lo[1],hi[0]>hi[1]?hi[0]:hi[1]);
    }else{
        if(hi[0]>lo[0])Span(lo[0],hi[0]);
        if(hi[1]>lo[1])Span(lo[1],hi[1]);
    }
    line++;
}
#endif
static void ScanRows(void){
    u8 *p=walk_scanrows+SFA2_HUD_LINES*3;
    u16 base=WALK_TOP*200;
    u8 bank=walk_front;
    for(u8 y=WALK_TOP;y<WALK_BOTTOM;y++){
        u16 address=base+(y<=WALK_FLOOR_START?base_scroll:RowCamera(camera,y))/2;
        *p++=bank;*p++=address>>8;*p++=address;
        base+=200;
    }
}
static void Present(void){
    /* History belongs to the completed back buffer. It is safe to prepare
     * while video repeats the old front; no shared scanout pointers change. */
    for(u8 i=0;i<2;i++){
        history[back-61][i]=current[i];

    }
#if SFA2_PLAYABLE
    for(u8 i=0;i<2;i++)effect_history[back-61][i]=effects[i];
#endif
    history_bg[back-61]=super_bg;history_banner[back-61]=banner;
#if SAMSHO4_BUILD
    history_camera_y[back-61]=camera_y;
#else
    history_slide[back-61]=banner_slide;
#endif
    history_camera[back-61]=camera;
#if WALK_HEIGHT == 128
    for(u8 i=0;i<2;i++){
        if(history_graphics[back-61][i]!=bounds_ids[i])
            memcpy(bounds[back-61][i],bounds[2][i],(u16)frame_cache[i].height*2);
        history_graphics[back-61][i]=bounds_ids[i];
    }
#endif
    /* Reserve eight whole lines for the shared pointer-table commit. Use the
     * earliest start/latest end of BOTH windows so menu transitions are safe.
     * Never mark busy while waiting: the previous front must remain visible. */
    __asm__ __volatile__(".global walk_publish_wait\nwalk_publish_wait:" ::: "memory");
    while(walk_ready&&sync_phase&&sync_pulse>=252-FIRST_RENDER_LINE-SFA2_VISIBLE_HEIGHT&&sync_pulse<=252-FIRST_RENDER_LINE+8);
    /* Frontend pages carry a palette in their invisible left margin.
     * Install it only at the same blanking-time commit as the new image. */
    if(super_bg!=history_bg[walk_front-61])
        Read(super_bg>=2&&super_bg!=253
#if SAMSHO4_BUILD
             &&super_bg!=5
#endif
             ?BackgroundAddress(super_bg):
#ifdef SS4_STAGE_HEADROOM
             /* A battle on a stage uses the stage's own color 0. */
             super_bg<2?SS4_HEADROOM_SLOT-16:
#endif
             0,walk_palette,16);
    walk_busy=1;
    __asm__ __volatile__(".global walk_publish_commit\nwalk_publish_commit:" ::: "memory");
    {
        u16 old=walk_front;walk_front=back;back=old;
        walk_shown[0]=x[0];walk_shown[1]=x[1];
        walk_shown[2]=left[0];walk_shown[3]=left[1];
        walk_shown[4]=frame;walk_shown[5]=camera;
        for(u8 i=0;i<2;i++){walk_actors[i]=actors[i];walk_actions[i]=actions[i];}
#if SFA2_PLAYABLE
        for(u8 i=0;i<2;i++)walk_effects[i]=effects[i];
#endif

        UpdatePalette();
    }
    if(!walk_presentations){
    /* HUD addresses never move; initialize them once. */
    for(u8 y=0;y<WALK_HEIGHT;y++){
        if(y>=SFA2_HUD_LINES&&y<WALK_BOTTOM)continue;
        u16 address=WALK_HUD_OFFSET+(u16)(y<WALK_TOP?y:y-(WALK_BOTTOM-WALK_TOP))*80;
        u8 *p=walk_scanrows+(u16)y*3;
        *p++=0;*p++=address>>8;*p=address;
    }
    }
    ScanRows();walk_presentations++;
    if(walk_ready)FrameWindow();

    walk_busy=0;
    __asm__ __volatile__(".global walk_presented\nwalk_presented:");
    line=WALK_TOP;

}
/* Leave seven whole scanlines before active video for a complete work unit,
 * including reaction physics, pose bounds and both history copies.
 * The emulator deadline guard is checked across the full action sequence.
 * Interrupts stay enabled to preserve sync/controller service. */
static u8 TimeForRow(void){
    return sync_phase==0||sync_pulse<=(252-first_render_line-render_lines_count)||sync_pulse>=(252-first_render_line+8);
}
/* Error display reuses pose bounds before gameplay starts. Text and pixels
 * need neither SD assets nor SPI RAM. 160x64 monochrome = 1280 bytes. */
static const u8 error_font[36][5] __attribute__((section(".text.error_font")))={{126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,65,62},{127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},{0,65,127,65,0},{48,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},{127,2,12,2,127},{127,2,4,8,127},{62,65,65,65,62},{127,9,9,9,6},{62,65,81,33,94},{127,9,25,41,70},{70,73,73,73,49},{1,1,127,1,1},{63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},{3,4,120,4,3},{97,81,73,69,67},{62,81,73,69,62},{0,66,127,64,0},{66,97,81,73,70},{33,65,69,75,49},{24,20,18,127,16},{39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},{54,73,73,73,54},{6,73,73,41,30}};
static void ErrorText(u8 y,const char *text,u8 length,u8 flash){
    u8 x=(160-length*6)/2;
    u8 *column=(u8 *)bounds+(u16)y*20+x/8;
    u8 mask=128>>(x&7);
    for(u8 i=0;i<length;i++){
        u8 ch=flash?pgm_read_byte(text+i):text[i];
        if(ch>='a'&&ch<='z')ch-=32;
        u8 glyph=ch>='A'&&ch<='Z'?ch-'A':ch>='0'&&ch<='9'?26+ch-'0':255;
        for(u8 dx=0;dx<6;dx++){
            u8 bits=(dx==5||glyph==255)?0:pgm_read_byte(&error_font[glyph][dx]);
            u8 *p=column;
            while(bits){if(bits&1)*p|=mask;bits>>=1;p+=20;}
            mask>>=1;if(!mask){mask=128;column++;}
        }
    }
}
static void ErrorTextP(u8 y,const char *text){ErrorText(y,text,strlen_P(text),1);}
static void LoadError(void){
    EmulatorHint(EMU_HINT_SPEED, 0);
    memset(bounds,0,1280);
    ErrorTextP(4,PSTR("ERROR"));
    if(walk_error==2){
        ErrorTextP(20,PSTR("NEED 4 MB SPI RAM"));
        if(!walk_spi_banks)ErrorTextP(34,PSTR("NO SPI RAM"));

    }else{
        const char *reason;
        switch(walk_error){
            case 1:reason=PSTR("SD FAILED");break;
            case 3:reason=PSTR("NO ROM");break;
            case 4:reason=PSTR("ROM SIZE");break;
            case 5:reason=PSTR("READ FAILED");break;
            default:reason=PSTR("SEEK FAILED");break;
        }
        ErrorTextP(24,reason);ErrorTextP(44,PSTR("CHECK SD"));
    }
    while(sync_phase!=0);
    SetRenderingParameters(100,64);
    __asm__ __volatile__(".global walk_error_ready\nwalk_error_ready:" ::: "memory");
}
#if SFA2_NET
static void NetworkError(void){
#if SAMSHO4_BUILD
    /* The cancel shortcut skips the error raster, but close can still wait. */
    AudioStop();
    if(ReadJoypad(0)&BTN_SELECT)return;
#else
    if(ReadJoypad(0)&BTN_SELECT)return;
    AudioStop();
#endif
    walk_error=1;memset(bounds,0,640);
    ErrorTextP(8,!network.error?PSTR("NO REPLY"):network.error==6?PSTR("DESYNC"):PSTR("NETWORK ERROR"));
    while(sync_phase!=0);
    SetRenderingParameters(116,32);WaitVsync(180);
    /* NetworkClose waits two VSYNC flags during reset. The video kernel only
     * raises that flag after scanout, so keep this raster alive until loading. */
}
/* Setup is outside combat; the physical input queue is exclusive scratch
 * while the ESP assigns seats. Never borrow the renderer's row workspace. */
static __attribute__((noinline)) void NetworkJoin(void){
    NetworkBegin((u8 *)&input_queue);
    AudioStop();walk_error=1;
    while(sync_phase!=0);
    SetRenderingParameters(116,32);
    memset(bounds,0,640);
    ErrorTextP(0,PSTR("UZENET CONNECTING"));
    ErrorTextP(16,PSTR("SELECT TO CANCEL"));
    u16 start=GetVsyncCounter();
    do {
        WaitVsync(1);NetworkPoll();
        if((ReadJoypad(0)&BTN_SELECT)||(u16)(GetVsyncCounter()-start)>1800)break;
    }while(network.phase<UMP_ROOM);
    while(network.phase==UMP_ROOM&&un_uart.serial.length)NetworkPoll();
    if(network.phase==UMP_ROOM){
        /* The ESP bounds/formats names; draw directly from the borrowed reply. */
        memset(bounds,0,640);
        for(u8 seat=0;seat<2;seat++){
            do{
                u8 *p=un_uart.request;p[2]=UM_DISPLAY_NAME;p[3]=seat;p[4]=20;
                NetworkRequest(NET_NAME,2);
                do{
                    WaitVsync(1);NetworkPoll();
                    if((ReadJoypad(0)&BTN_SELECT)||(u16)(GetVsyncCounter()-start)>1800)goto failed;
                }while(network.phase==NET_NAME||un_uart.serial.length);
                if(network.phase!=NET_NAME_READY)goto failed;
                if(!network.count)continue; /* Remote profile still arriving. */
            }while(!network.count);
            const u8 *v=un_uart.serial.rx.data;
            if(network.count<5||v[3]!=seat||v[4]>20||network.count!=5+v[4])goto failed;
            ErrorText(seat*16,(const char *)v+5,v[4],0);
        }
        __asm__ __volatile__(".global network_names_ready\nnetwork_names_ready:" ::: "memory");
        WaitVsync(120);
        GameNetworkState(1);network.count=0;network.phase=UMP_ROOM;
        game_player=game_opponent=0;game_mode=1;game_difficulty=1;
#if !SAMSHO4_BUILD
        game_campaign=1;
#endif
        game_net_hold=128;GameOpenSelect();
    }else {
failed:
        NetworkError();
        NetworkClose();GameOpenTitle();
    }
    memset(&input_queue,0,sizeof input_queue);loaded_menu=255;
    /* Asset loading waits for VSYNC before replacing this status raster. */
}
#endif

static void LoadingBar(u32 bytes){
    load_step=bytes/160+1;load_fraction=0;load_pixel=0;walk_load_bytes=0;
    memset(bounds,0,20);walk_error=255;
    SetRenderingParameters(FIRST_RENDER_LINE+SFA2_VISIBLE_HEIGHT/2,1);
}
static u8 CopyDiskBank(u32 source,u32 address,u32 bytes){
    walk_load_bytes+=bytes;
    if(walk_error==254)return 0; /* Size-only loading plan; no disk/SPI transfer. */
    /* bounds[2] is inactive while loading and rebuilt before composition.
     * Read through each sector boundary once; SPI writes stay bounded. */
    u8 *buffer=(u8 *)bounds[2];
    if(pf_lseek(61952UL+source)!=FR_OK)return 6;
    while(bytes){
        u16 amount=512-(((FATFS *)walk_cache)->fptr&511);
        if(bytes<amount)amount=bytes;
        UINT got;
        if(pf_read(buffer,amount,&got)!=FR_OK||got!=amount)return 5;
        u8 *next=buffer;
        while(amount){
            u8 n=amount>128?128:amount;
            SpiRamWriteFrom(address>>16,(u16)address,next,n);
            address+=n;bytes-=n;amount-=n;next+=n;
            load_fraction+=n;
            while(load_fraction>=load_step&&load_pixel<160){
                load_fraction-=load_step;
                ((u8 *)bounds)[load_pixel/8]|=128>>(load_pixel&7);load_pixel++;
            }
        }
    }
    return 0;
}
#if SAMSHO4_BUILD
static __attribute__((noinline)) u8 LoadMatchBanks(void){
    u32 plan[2];
    Read(SS4_SOUND_DIRECTORY+((u16)FighterIdentity(0)*SS4_FIGHTER_COUNT+FighterIdentity(1))*8,plan,8);
    /* Preflight caches the plan in inactive story RAM. The transfer pass
     * reuses it without another SD seek or sector read. */
    if(walk_error==254){
        walk_error=255;
        u8 result=CopyDiskBank(plan[0],SS4_STORY_SLOT,4+(u16)plan[1]*12);
        walk_error=254;
        walk_load_bytes-=4+(u16)plan[1]*12;
        if(result)return result;
    }
    Read(SS4_STORY_SLOT,walk_cache+248,4);
    for(u8 i=0;i<plan[1];i++){
        u32 bank[3];Read(SS4_STORY_SLOT+4+(u16)i*12,bank,sizeof bank);
        u8 result=CopyDiskBank(bank[0],bank[1],bank[2]);
        if(result)return result;
    }
    return 0;
}
#endif
static __attribute__((noinline)) u8 OpenGameArchive(void){
    FATFS *fs=(FATFS *)walk_cache;
    if(pf_mount(fs)!=FR_OK)return 1;
    if(pf_open(GAME_ROM_NAME)!=FR_OK)return 3;
    return fs->fsize==61952UL+ARCHIVE_BYTES?0:4;
}

static __attribute__((noinline)) u8 LoadFighterBanks(void){
#if SAMSHO4_BUILD
    /* Both passes run before composition can reuse the FATFS scratch. */
    u8 archive_result=walk_error==254?OpenGameArchive():0;
#else
    u8 archive_result=OpenGameArchive();
#endif
    if(archive_result)return archive_result;
#if SAMSHO4_BUILD
    extern u8 ss4_single_battle;
    if(game_menu==4){
        extern u8 Ss4EndingFirst(u8),Ss4EndingCount(u8);
        u16 page=Ss4EndingFirst(game_player);
        u8 result=CopyDiskBank(SS4_STORY_OFFSET+(u32)page*25600,WALK_SPRITE_OFFSET,
                              (u32)Ss4EndingCount(game_player)*25600);
        if(!result&&walk_error!=254)loaded_fighters[0]=255;
        return result;
    }
    u8 boot_result=BootCopy(4,SS4_MENU_BOOT_INDEX,boot_loaded);
#else
    u8 boot_result=BootCopy(4,BOOT_PLAN_COUNT,boot_loaded);
#endif
    if(boot_result)return boot_result;
    if(walk_error!=254)boot_loaded=BOOT_RESIDENT_BYTES;
#if !SAMSHO4_BUILD
    if(game_menu==2){
        u32 title=(u32)FIGHTER_COUNT*25600;
        u8 result=CopyDiskBank(SELECT_DISK_OFFSET+title,SELECT_BG_OFFSET+title,25600);
        if(!result&&walk_error!=254){loaded_menu=2;loaded_fighters[0]=255;}
        return result;
    }
    if(game_menu==1){
        u8 result=CopyDiskBank(SELECT_DISK_OFFSET,SELECT_BG_OFFSET,(u32)FIGHTER_COUNT*25600);
        if(!result&&walk_error!=254){loaded_menu=1;loaded_fighters[0]=255;}
        return result;
    }
#endif
#if SAMSHO4_BUILD
    if(walk_error!=254)loaded_menu=0;
    if(loaded_fighters[0]!=FighterIdentity(0)||loaded_fighters[1]!=FighterIdentity(1)){
        u8 result=LoadMatchBanks();
        if(result)return result;
        if(walk_error!=254)for(u8 slot=0;slot<2;slot++)loaded_fighters[slot]=FighterIdentity(slot);
    }
#else
    u8 alternate=FighterIdentity(0)==FighterIdentity(1);
    if(walk_error!=254)loaded_menu=0;
    for(u8 slot=0;slot<2;slot++){
        u8 identity=FighterIdentity(slot);
        if(identity==loaded_fighters[slot]&&(!slot||loaded_alternate==alternate))continue;
        u8 result;
        {
            FighterDiskBank bank;Read(FIGHTER_DIRECTORY_SLOT+(u16)identity*16,&bank,sizeof bank);
            result=CopyDiskBank(slot&&alternate?bank.alternate:bank.normal,WALK_SPRITE_OFFSET+(slot?ALTERNATE_GRAPHICS_DELTA:0),bank.bytes);
        }
        if(result)return result;
        if(walk_error!=254){loaded_fighters[slot]=identity;if(slot)loaded_alternate=alternate;}
    }
#endif
    if(loaded_stage!=FighterIdentity(1)
#if SAMSHO4_BUILD
       ||game_menu==3
#endif
      ){
        u32 source;
#if SAMSHO4_BUILD
        if(game_menu==3){
            static const u8 pages[] PROGMEM=SS4_STORY_PAGES;
            u8 page=pgm_read_byte(pages+game_player)+ss4_single_battle;
            u32 scene[2];
            Read(SS4_SCENE_DIRECTORY+(u16)page*sizeof scene,scene,sizeof scene);
            u8 result=CopyDiskBank(scene[1],SS4_STORY_SLOT,25600);
            if(result)return result;
            source=scene[0];
        }else
#endif
        Read(FIGHTER_DIRECTORY_SLOT+(u16)FighterIdentity(1)*16+12,&source,4);
        u8 result=CopyDiskBank(source,WALK_BG_OFFSET,25600);
#ifdef SS4_STAGE_HEADROOM
        /* The stage's battle palette and its rows above its resting view, for the camera's pan. */
        if(!result)result=CopyDiskBank(source-SS4_STAGE_HEADROOM*200UL-16,SS4_HEADROOM_SLOT-16,SS4_STAGE_HEADROOM*200UL+16);
#endif
        #if !SAMSHO4_BUILD
        if(!result)result=CopyDiskBank(source+25600,SUPER_BG_OFFSET,25600);
#endif
        u32 music[2];Read(MUSIC_DIRECTORY_SLOT+(u16)FighterIdentity(1)*8,music,8);
#if SAMSHO4_BUILD
        /* Longer tracks go on between and after the two framebuffers. */
        static const u32 regions[][2] PROGMEM={{MUSIC_SLOT,SS4_MUSIC_PRIMARY_BYTES},{SS4_MUSIC_GAP,SS4_MUSIC_GAP_BYTES},{SS4_MUSIC_TAIL,0x400000UL-SS4_MUSIC_TAIL}};
        for(u8 n=0;n<3&&music[1]&&!result;n++){
            u32 amount=pgm_read_dword(&regions[n][1]);
            if(amount>music[1])amount=music[1];
            result=CopyDiskBank(music[0],pgm_read_dword(&regions[n][0]),amount);
            music[0]+=amount;music[1]-=amount;
        }
#else
        if(!result)result=CopyDiskBank(music[0],MUSIC_SLOT,music[1]);
#endif
        if(result)return result;
        if(walk_error!=254)loaded_stage=FighterIdentity(1);

    }
#if !SAMSHO4_BUILD
    if(game_menu==3){
        u16 pair=(u16)game_player*FIGHTER_COUNT+FighterIdentity(1);
        if(loaded_versus!=pair){
            u8 result=CopyDiskBank(ARCHIVE_VERSUS_BASE+(u32)pair*25600,VS_BG_SLOT,25600);
            if(result)return result;if(walk_error!=254)loaded_versus=pair;
        }
    }
#endif
    return 0;
}
#if SAMSHO4_BUILD
/* Menus share fighter-art RAM. Restore their pages after every fight. */
static __attribute__((noinline)) u8 LoadSceneBanks(void){
    if(!game_menu||game_menu>=3)return LoadFighterBanks();
    if(loaded_stage==255)return 0;
    u8 result=walk_error==254?OpenGameArchive():0;
    if(!result)result=BootCopy(SS4_MENU_BOOT_INDEX,BOOT_PLAN_COUNT,0);
    if(!result&&walk_error!=254){loaded_stage=255;loaded_fighters[0]=255;}
    return result;
}
#else
#define LoadSceneBanks LoadFighterBanks
#endif
/* Asset transitions must not inflate the stack frame held during combat. */
static __attribute__((noinline)) void LoadSelectedAssets(void){
#if !SAMSHO4_BUILD
    HapticStop();
#endif
    WaitVsync(1);
    walk_load_count++;walk_load_bytes=0;
    walk_ready=0;
#if !SAMSHO4_BUILD
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){SetUserPostVsyncCallback(0);}
#endif
    AudioStop();
    while(sync_phase!=0);
    SetRenderingParameters(FIRST_RENDER_LINE,0);
    EmulatorHint(EMU_HINT_SPEED, 1);
    walk_error=254;
    /* CopyDiskBank's sector buffer also caches one sector for the disk reader. */
    disk_cache=(u8 *)bounds[2];disk_cache_lba=~0UL;
    u8 result=LoadSceneBanks();
    if(!result){LoadingBar(walk_load_bytes);result=LoadSceneBanks();}
    disk_cache=0;
    EmulatorHint(EMU_HINT_SPEED, 0); /* Before audio, input capture and the network barrier. */
    if(!result){memset(bounds,255,20);load_pixel=160;}
    while(sync_phase!=0);
    SetRenderingParameters(FIRST_RENDER_LINE,0);walk_error=result;
    if(result){LoadError();for(;;)WaitVsync(1);}
    FighterTableInvalidate();
#if SAMSHO4_BUILD
    if(!game_menu)StartSelectedMatch();
    else if(game_menu==3){
        u16 previous=game.previous[0];
        GameReset();
        game.previous[0]=previous;
    }
#else
    GameReloadFighters();
#endif
    cached_ids[0]=cached_ids[1]=bounds_ids[0]=bounds_ids[1]=65535;
    history_bg[0]=history_bg[1]=255;repaint_part=0;hud_opponent=255;
#if SAMSHO4_BUILD
    camera_y=0;
#endif
    memset(history_graphics,255,sizeof history_graphics);
    input_queue.tail=input_queue.head;
    work_skips=hud_defer=game_cpu_defer=0;
    GameSnapshot();while(hud_pending)HudRow();
    for(u8 pass=0;pass<2;pass++){
        Poses();line=WALK_TOP;while(line<WALK_BOTTOM)Row();Present();
    }
    SelectMusic();
#if !SAMSHO4_BUILD
    AudioStart();
#endif
    while(sync_phase!=0);
    FrameWindow();walk_ready=1;
#if !SAMSHO4_BUILD
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){SetUserPostVsyncCallback(CaptureInput);}
#endif
#if SFA2_NET
    if(game_menu!=2)NetworkFence(UM_BARRIER,game_menu);
#endif
#if SAMSHO4_BUILD
    /* Start after both peers finish loading and the regular refill cadence resumes. */
    AudioStart();
#endif
}
int main(void){
#if SFA2_NET
    UCSR0B=0; /* Custom polling owns UART; kernel's stock rings stay disabled. */
#endif
    SetRenderingParameters(FIRST_RENDER_LINE,0);
    while(sync_phase!=0);
    load_pixel=160; /* Startup preloads silently; later loads use the bar. */
    __asm__ __volatile__(".global walk_loading_ready\nwalk_loading_ready:" ::: "memory");
#if SAMSHO4_BUILD
    game_mode=1;
    game_opponent=1;
    GameOpenTitle();
#else
    game_campaign=1;
#endif
    __asm__ __volatile__(".global walk_frontend\nwalk_frontend:" ::: "memory");
    u8 result=Load();
    walk_error=result;
    if(walk_error){LoadError();for(;;)WaitVsync(1);}
#if SFA2_PLAYABLE
#if !SAMSHO4_BUILD
    if(game_campaign){GameOpenTitle();game.previous[0]=GameController(ReadJoypad(0));}else {
        result=LoadFighterBanks();
        if(result){walk_error=result;LoadError();for(;;)WaitVsync(1);}
        FighterTableInvalidate();
        GameStartFight();
    }
#endif
    GameSnapshot();
    while(hud_pending)HudRow();
#endif
    Poses();
    line=WALK_TOP;
    while(line<WALK_BOTTOM){AudioRefill();Row();}
    Present();
    /* SD load duration varies. Enabling midway through the active window
     * would start a full raster too late and wrap the sync counter. */
    while(sync_phase!=0);
    ClearVsyncFlag();
    if(!game_campaign){SelectMusic();AudioStart();}
    AudioRefill();
    FrameWindow();
    walk_ready=1;
#if SFA2_PLAYABLE && !SAMSHO4_BUILD
    /* Register only after loading/initial composition; no startup backlog.
     * The kernel calls this after ReadControllers and audio's vsync service. */
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){SetUserPostVsyncCallback(CaptureInput);}
#elif !SFA2_PLAYABLE
    last_tick=VideoTick();
#endif
    u8 poses_pending=1;
    for(;;){
        WaitVsync(1);
#if SFA2_NET
        NetworkPoll();
#endif
        AudioRefill();
        AudioTick();
        u8 presented=0;
        /* Prepare the next back buffer in unused blanking time, but publish
         * at most once per video field. Simulation catches up at snapshot time. */
        while(TimeForRow()){
#if SFA2_NET
            NetworkPoll();
#endif
            if(line==WALK_BOTTOM){
                if(presented)break;
                Present();presented=1;poses_pending=1;
            }else if(poses_pending){
                /* Every SPI transfer waits independently at the video boundary.
                 * A gameplay batch may span scanout with the bus released. */
                __asm__ __volatile__(".global scene_begin\nscene_begin:");
                Advance();Poses();poses_pending=0;
                __asm__ __volatile__(".global scene_poses_done\nscene_poses_done:");
#if SFA2_PLAYABLE
            }else if(hud_pending){HudRow();
#endif
            }else {
#if SAMSHO4_BUILD
                AudioRefill();
#endif
                Rows();
            }
#if SAMSHO4_BUILD
            /* A long draw can finish just before active scanout. If the
             * blanking budget has ended, refill as soon as the SPI guard
             * releases the bus instead of waiting for the next VSYNC. */
            if(!TimeForRow()){AudioRefill();break;}
#endif
        }
    }
}




