/* GPL-3.0-or-later. Runtime walking/scrolling SPI compositor prototype. */
#include <uzebox.h>
#include <avr/pgmspace.h>
#include <string.h>
#include <stdlib.h>
#include <spiram.h>
#include <petitfatfs/pff.h>
#include "fat_abi.h"
#include "assets.h"
#include "archive_assets.h"
#include "spark_assets.h"
#include "dialogue_assets.h"
#include "frontend_assets.h"
#include "menu_assets.h"
#include "select_layout.h"
#include "hud_layout.h"
#include "announcer_assets.h"
#include "stage_scroll.h"
#include "bus.h"
#include "frames.h"
#include "game.h"
#include "network.h"
#if SFA2_ASM_LOADER
#define LOADER_LINK
#else
#define LOADER_LINK static
#endif
LOADER_LINK u16 load_step,load_fraction;
#if SFA2_ASM_SCENE
#define SCENE_LINK
#else
#define SCENE_LINK static
#endif
#if SFA2_ASM_PRESENTATION
#define UI_LINK
#else
#define UI_LINK static
#endif
#include "input_queue.h"
#include "haptics.h"
#include "frame_budget.h"
/* Export only the state accessed by the optional assembly compositor. */
#if SFA2_ASM_ROW || SFA2_ASM_SPAN || SFA2_ASM_PRESENTATION || SFA2_ASM_SCENE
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
LOADER_LINK u8 CopyDiskBank(u32 source,u32 address,u32 bytes);
#ifdef DIALOGUE_DIRECTORY_SLOT
extern u8 CopySceneBank(u8 entry,u8 pages);
#endif
LOADER_LINK void LoadingBar(u32 bytes);
#if SFA2_NET
static void NetworkJoin(void);
static void NetworkError(void);
#endif
volatile u8 load_pixel;
LOADER_LINK u8 loaded_fighters[2]={255,255};
LOADER_LINK u8 loaded_stage=255,loaded_music=255,loaded_alternate;
LOADER_LINK u16 loaded_versus=65535;
LOADER_LINK u8 loaded_menu;
LOADER_LINK u8 dialogue_pages;
LOADER_LINK u8 menu_idle_dirty;
#if SFA2_ASM_LOADER
extern u16 SceneKey(void);
#else
static __attribute__((noinline)) u16 SceneKey(void){return game.match_over?324+game_player:(u16)game_player*FIGHTER_COUNT+FighterIdentity(1);}
#endif
#if SFA2_ASM_PRESENTATION
extern u8 DialoguePhase(void);
#else
static __attribute__((noinline)) u8 DialoguePhase(void){
    if(game_menu!=3)return 0;
    u8 page=(game_prefight-1)/300;
    return page<dialogue_pages?page+1:0;
}
#endif

#if SFA2_ASM_PRESENTATION
extern u8 DesiredMusic(void);
#else
static __attribute__((noinline)) u8 DesiredMusic(void){return game_menu==2?(loaded_music==21?21:255):game_menu==3?(DialoguePhase()?22:FIGHTER_COUNT+1):game_menu?FIGHTER_COUNT:FighterIdentity(1);}
#endif
#if SFA2_ASM_PRESENTATION
extern void SelectMusic(void);
#else
static void SelectMusic(void){loaded_music=DesiredMusic();AudioSelectTrack(loaded_music);}
#endif
typedef struct {u32 normal,alternate,bytes;} FighterDiskBank;

extern u8 walk_palette[],walk_cache[];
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
SCENE_LINK u16 history_graphics[2][2],bounds_ids[2]={65535,65535};
COMPOSITOR_LINK u8 dirty_actor[2];
COMPOSITOR_LINK u8 history_camera[2],base_scroll,old_base_scroll;
COMPOSITOR_LINK s16 row_shift;
COMPOSITOR_LINK u32 scene_background;
COMPOSITOR_LINK u8 super_bg,history_bg[2]={255,255},repaint_part,history_banner[2];
COMPOSITOR_LINK u8 banner,banner_slide,banner_y=52;
COMPOSITOR_LINK u8 history_slide[2],banner_dirty;
#if !SFA2_ASM_PRESENTATION
static const u8 menu_idle_counts[] PROGMEM=MENU_IDLE_COUNTS;
static const u8 scroll_rates[] PROGMEM=WALK_SCROLL_TAIL;
#endif
#if SFA2_ASM_PRESENTATION
extern u8 RowCamera(u8 cam,u8 y);
#else
ROW_LINK u8 RowCamera(u8 cam,u8 y){
    if(super_bg==253)return 120;
    if(super_bg>=2)return cam;
    u8 rate=y<WALK_SCROLL_PREFIX?WALK_SCROLL_CONSTANT:pgm_read_byte(scroll_rates+y-WALK_SCROLL_PREFIX);
    /* Round symmetrically to a packed pixel pair. Truncating twice caused
     * one-sided stair steps and a twitch when crossing the center camera. */
    s16 offset=((s16)cam-120)*rate;
    return 120+(offset<0?-(((-offset+128)>>8)*2):((offset+128)>>8)*2);
}
#endif
#if WALK_HEIGHT == 128
/* Two displayed-buffer histories plus the scene under construction.
 * Bounds are relative to each pose, rounded out to packed pixel pairs. */
u8 bounds[3][2][WALK_HEIGHT][2];
#endif
u8 walk_scanrows[WALK_HEIGHT*3+3];
u8 * volatile walk_scanstart=walk_scanrows;
/* Selection uses source rows 17..126. Keep their physical screen positions.
 * All resident idle poses and both cursor colors fit inside this envelope. */
#if SFA2_ASM_PRESENTATION
extern void FrameWindow(void);
#else
static void FrameWindow(void){
    u8 crop=game_menu==1?SFA2_SELECT_CROP:0;
    walk_scanstart=walk_scanrows+crop*3;
    SetRenderingParameters(FIRST_RENDER_LINE+crop,crop?SFA2_SELECT_HEIGHT:SFA2_VISIBLE_HEIGHT);
}
#endif
typedef struct {u32 address;u8 width,height,x;s8 y;} Actor;
COMPOSITOR_LINK Actor actors[2] __attribute__((nocommon));
/* Debugger aliases are valid at walk_presented, before the next snapshot. */
extern Actor walk_actors[2] __attribute__((alias("actors"),used));
u8 walk_vertical_flip[2];
u8 walk_first_actor;
volatile u8 walk_actions[2];
SCENE_LINK u8 actions[2];
/* SD loading is finished before HUD/composition starts. The scanout kernel
 * never reads walk_cache, so reuse that 256-byte loader scratch for rows. */
#define row walk_cache
COMPOSITOR_LINK u8 line;
SCENE_LINK FrameDescriptor frame_cache[2];
UI_LINK u16 frame_ids[2]={0,48},cached_ids[2]={65535,65535};
static u8 remaining[2]={1,1};
static u16 last_tick;
volatile u16 walk_scene_tick;
UI_LINK u8 x[2]={8,112},left[2]={0,1},frame,camera_left;
COMPOSITOR_LINK u8 camera=120;
#if SFA2_PLAYABLE
UI_LINK InputQueue input_queue;
UI_LINK u8 work_skips,hud_defer;
#if SFA2_ASM_PRESENTATION
extern void UpdatePalette(void);
#else
static __attribute__((noinline)) void UpdatePalette(void){
    /* The original stage dims without flashing. Its extra dark shade is
     * exclusive to backdrop pixels; fighter/HUD palette entries stay intact. */
    walk_palette[15]=history_bg[walk_front-61]==253?((GetVsyncCounter()&4)?((GetVsyncCounter()&8)?7:245):255):(history_bg[walk_front-61]==1||history_bg[walk_front-61]==254)?SUPER_BG_COLOR:0;
}
#endif
volatile u8 capture_input_enabled;
#if SFA2_ASM_PRESENTATION
extern void CaptureInput(void);
#else
void CaptureInput(void){
    if(!capture_input_enabled)return;
    UpdatePalette();
    HapticTick();
#if SFA2_NET
    if(network.phase)return;
#endif
    InputQueuePushPair(&input_queue,GameController(ReadJoypad(0)),GameController(ReadJoypad(1)));
}
#endif
UI_LINK u16 hud_pending;
COMPOSITOR_LINK u8 hud_combo[2];
UI_LINK u8 hud_phase;
UI_LINK u8 hud_sides;
UI_LINK u8 hud_seconds=255;
UI_LINK u8 hud_hp[2],hud_wins[2],hud_super[2],hud_flash[2],hud_opponent=255;
#if SFA2_ASM_PRESENTATION
extern u32 BackgroundAddress(u8 id);
#else
static __attribute__((noinline)) u32 BackgroundAddress(u8 id){
    if(id==254)return VS_BG_SLOT;
    if(id==253)return KO_BG_SLOT;
    if(id>=248)return Z_BG_OFFSET+(u32)(id-248)*25600;
    if(id>=128&&id<160)return (game.match_over?SELECT_BG_OFFSET:MENU_IDLE_SLOT)+(u32)(id-128)*25600;
    if(id>=2)return SELECT_BG_OFFSET+(u32)(id-2)*25600;
    return id?SUPER_BG_OFFSET:WALK_BG_OFFSET;
}
#endif
/* Effects use rectangular dirty bounds, not another full-height bounds cache. */
typedef struct {s16 x;u8 width,skip,face;s8 top;} EffectSprite;
COMPOSITOR_LINK EffectSprite effects[4] __attribute__((nocommon));
extern s16 spark_x[2];
extern u8 spark_height[2];
u8 hit_spark[2]; /* Low nibble counts simulation updates; bit 4 marks a block. */
COMPOSITOR_LINK EffectSprite effect_history[2][4];
COMPOSITOR_LINK u8 dirty_effect[2];
extern EffectSprite walk_effects[4] __attribute__((alias("effects"),used));
#define EFFECT_TOP (WALK_FEET-42)
#include "presentation_abi.h"
/* Snapshot and update in scanline-sized work units, sharing the compositor row. */
#if SFA2_ASM_PRESENTATION
extern void SetEffect(EffectSprite *e,u8 active,s16 px,u8 face,u8 height);
#else
static __attribute__((noinline)) void SetEffect(EffectSprite *e,u8 active,s16 px,u8 face,u8 height){
    px=(px-camera)&~1;
    e->width=0;
    if(!active||game_menu||px>=160||px<=-(s16)PROJECTILE_WIDTH)return;
    e->skip=px<0?-px:0;
    px+=e->skip;
    e->width=PROJECTILE_WIDTH-e->skip;
    if(px+e->width>160)e->width=160-px;
    e->x=camera+px;
    e->face=face;
    e->top=WALK_FEET-8-height;
}
#endif
#if SFA2_ASM_PRESENTATION
extern u16 MenuFrame(void);
#else
static __attribute__((noinline)) u16 MenuFrame(void){
    u16 first=0;
    for(u8 n=0;n<game_player;n++)first+=pgm_read_byte(menu_idle_counts+n);
    u8 count=pgm_read_byte(menu_idle_counts+game_player);
    return 0x8000| (first+game.tick%count);
}
#endif
#if SFA2_ASM_PRESENTATION
extern void GameSnapshot(void);
#else
static void GameSnapshot(void){
    /* All combat HUDs share one layout. Matchup IDs can exceed the menu
     * discriminator as the roster grows, and are not HUD identities. */
    u8 versus=game.tick<48?248+(u8)game.tick/16:254;
    u8 dialogue=DialoguePhase();
    if(dialogue)versus=128+dialogue_pages-dialogue;
    u8 menu_page=game_menu==2?FIGHTER_COUNT:game_player;
    u8 panel=game_menu==3?versus:game_menu?192+menu_page:0;
    u8 refresh=hud_opponent!=panel;
    u8 update_hud=refresh||!hud_defer;
    super_bg=game_super_ko?253:GameSuperPause()!=0;
    u8 cue=GameRoundBanner();
    banner_y=game_menu==2?96:game_menu==1?18:52;
    if(cue>=6){banner=cue;banner_slide=0;}
    else if(cue){
        if(cue!=banner)banner_slide=128;
        else if(banner_slide)banner_slide-=16;
        banner=cue;
    }else if((banner==4||banner==5)&&banner_slide<128)banner_slide+=16;
    else banner=0;
    s16 center=(game.fighter[0].x+game.fighter[1].x)/2-64;
    camera=center<0?0:center>240?240:center&~1;
    for(u8 i=0;i<2;i++){
        x[i]=game.fighter[i].x-camera;left[i]=game.fighter[i].face;
        frame_ids[i]=game_menu?0:GamePose(i);
        if(game_menu==1&&!i){
            frame_ids[i]=MenuFrame();
        }
        if(update_hud){
            u8 hits=game.combo_hits[i^1];
            if(hits<2)hits=0;
            hud_combo[i]=game_menu?0:hits;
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
        Projectile *p=&game.projectile[i];
        u8 face=p->face|(walk_presentations&2);
        if(SFA2_FULL_ROSTER&&FighterIdentity(i)==17&&game.shot_strength[i]>=3)face|=4;
        SetEffect(&effects[i], p->active, p->x-PROJECTILE_WIDTH/2,
            face, ((uint16_t)GameShotHeight(i)*5+3)/7+(FighterIdentity(i)==8?11:0));
        u8 age=hit_spark[i]&15;
        SetEffect(&effects[i+2],age,spark_x[i],
            8+(hit_spark[i]>>4)*3+(age>9?0:age>3?1:2),spark_height[i]);
    }
    if(game_menu){
        super_bg=game_menu==3?versus:2+menu_page;camera=120;x[0]=94;left[0]=0;
        if(game_menu==1){frame_ids[1]=0x8000|MENU_CURSOR_FIRST|0;frame_ids[1]+=!!(game.tick&16);left[1]=0;}
    }
    if(update_hud){
        if(hud_seconds!=game_seconds){hud_seconds=game_seconds;hud_pending|=0x001f;hud_sides=3;}
        if(hud_opponent!=panel){hud_opponent=panel;hud_pending=0x003f;hud_sides=3;}
        hud_phase=(hud_phase+1)&3;
    }
    frame=game.tick&31;
}
#endif
#if SFA2_ASM_PRESENTATION
extern void HudPixel(u8 x,u8 color);
#else
static void HudPixel(u8 x,u8 color){
    if(x&1)row[x/2]=(row[x/2]&0xf0)|color;
    else row[x/2]=(row[x/2]&15)|(color<<4);
}
#endif
#if SFA2_ASM_PRESENTATION
extern void HudDigit(u8 x,u8 digit,u8 y);
#else
static __attribute__((noinline)) void HudDigit(u8 x,u8 digit,u8 y){
    static const u16 digits[10] PROGMEM={0x7b6f,0x2492,0x73e7,0x73cf,0x5bc9,0x79cf,0x79ef,0x7249,0x7bef,0x7bcf};
    u16 bits=pgm_read_word(digits+digit)>>(12-y*3);
    for(u8 j=0;j<3;j++)HudPixel(x+j,bits&(4>>j)?HUD_LIGHT:HUD_DARK);
}
#endif
#if SFA2_ASM_PRESENTATION
extern void HudRow(void);
#else
static void HudRow(void){
    u8 first=hud_sides==2,last=hud_sides==1?1:2;
    u8 y=0;u16 bit=1;while(!(hud_pending&bit)){bit<<=1;y++;}
    hud_pending&=~bit;
    if(!hud_pending)hud_sides=0;
    if(hud_opponent>=128){
        u8 panel=hud_opponent;
        if(panel>=192&&panel<248)panel-=190;
        AudioRead(BackgroundAddress(panel)+(u16)y*200+60,row,80);
        AudioWrite(0,WALK_HUD_OFFSET+(u16)y*80,row,80);return;
    }
    for(u8 i=first;i<last;i++){
        memset(row+i*40,HUD_DARK*17,40);
        u8 x=i?94:4;
        u8 value=y<3?G_MAX_HP-hud_hp[i]:hud_super[i];
        u8 filled=(u16)value*62/G_MAX_HP;
        if(y<3||y==4||y==5)for(u8 j=0;j<62;j++){
            u8 distance=i?61-j:j,color;
            color=y<3?(distance<filled?HUD_LIFE:HUD_LIGHT):
                j==20||j==41?HUD_DARK:distance<filled&&!hud_flash[i]?HUD_LIFE:HUD_LIGHT;
            HudPixel(x+j,color);
        }
        if(y<3||y==4||y==5){HudPixel(x-1,y<3?HUD_LIGHT:HUD_LIFE);HudPixel(x+62,y<3?HUD_LIGHT:HUD_LIFE);}
        if(y<3)for(u8 mark=0;mark<2;mark++)HudPixel(i?SFA2_WIN_RIGHT_FIRST-mark*2:SFA2_WIN_LEFT_FIRST+mark*2,hud_wins[i]>mark?HUD_LIFE:HUD_DARK);
    }
    if(y<5)for(u8 i=first;i<last;i++){
        HudDigit(76+i*4,i?hud_seconds%10:hud_seconds/10,y);

    }
    AudioWrite(0,WALK_HUD_OFFSET+(u16)y*80+first*40,row+first*40,(last-first)*40);
}
#endif

#endif
static u16 VideoTick(void){
    return GetVsyncCounter();
}

static void Read(u32 address,void *dst,u16 n){
    AudioRead(address,dst,n);
}
#include "intro_stream.h"
LOADER_LINK u32 boot_loaded;
#if SFA2_ASM_LOADER
extern u8 BootCopy(u8 first,u8 last,u32 hidden);
#else
static u8 BootCopy(u8 first,u8 last,u32 hidden){
    for(u8 i=first;i<last;i++){
        u32 bank[3];Read(BOOT_PLAN_SLOT+(u16)i*12,bank,12);
        if(hidden>=bank[2]){hidden-=bank[2];continue;}
        u8 result=CopyDiskBank(bank[0]+hidden,bank[1]+hidden,bank[2]-hidden);
        if(result)return result;hidden=0;
    }
    return 0;
}
#endif
#if SFA2_ASM_LOADER
extern u8 Load(void);
#else
static __attribute__((noinline)) u8 Load(void){
    EmulatorHint(EMU_HINT_SPEED, 1);
    walk_load_count++;
    FATFS *fs=(FATFS *)walk_cache;
    u8 *buffer=walk_cache+sizeof(FATFS);
    UINT got;u32 address=0;
    if(pf_mount(fs)!=FR_OK)return 1;
    walk_spi_banks=SpiRamInitGetSize();
    if(walk_spi_banks<64)return 2;
    if(pf_open("SFA2.UZE")!=FR_OK)return 3;
    if(fs->fsize!=61952UL+ARCHIVE_BYTES)return 4;
    u8 result=CopyDiskBank(ARCHIVE_AUDIO_DIRECTORY,AUDIO_DIRECTORY_SLOT,AUDIO_DIRECTORY_BYTES);
    if(!result)result=CopyDiskBank(SPARK_DISK,SPARK_SLOT,SPARK_BYTES);
    /* GUI samples and their descriptors must survive an immediate movie skip. */
#ifdef BOOT_MENU_INITIAL_PLAN_END
    if(!result)result=BootCopy(0,BOOT_MENU_INITIAL_PLAN_END,0);
#else
    if(!result)result=BootCopy(0,5,0);
#endif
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
            NetworkError();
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
                 (player&~game.previous[0]&(G_START|G_A|G_B))){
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
        {
            u8 phase=DialoguePhase();
            if(phase&&(player&~game.previous[0]&(G_B|G_Y|G_A|G_X)))game_prefight=(phase-1)*300U+1;
            GameTickPair(player,second);
        }
        if(loaded_menu!=game_menu||(!game_menu&&(loaded_fighters[0]!=FighterIdentity(0)||loaded_fighters[1]!=FighterIdentity(1)||loaded_stage!=FighterIdentity(1)))||(game_menu==3&&loaded_versus!=SceneKey())){
            LoadSelectedAssets();stop=input_queue.head;
        }
        if(loaded_music!=DesiredMusic()){AudioStop();SelectMusic();AudioStart();}
          __asm__ __volatile__(".global audio_events_begin\naudio_events_begin:" ::: "memory");
          AudioGameEvents();AudioRefill();walk_scene_tick++;
#if SFA2_NET
        if(network.phase){
            if(game_menu==2){NetworkFence(UM_END,0);NetworkClose();memset(&input_queue,0,sizeof input_queue);}
            else {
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
#if SFA2_ASM_SCENE
extern u8 ActorPriority(u8 i);
#else
static u8 ActorPriority(u8 i){
    Fighter *f=&game.fighter[i];
    if(f->lift)return 3;
    if(f->state==G_DOWNED||(f->state==G_KO&&game.reaction[i].phase==5))return 0;
    if((f->state>=G_CROUCH&&f->state<=G_CROUCH_BLOCK)||f->state==G_RISE)return 1;
    return 2;
}
#endif
#if SFA2_ASM_SCENE
extern u8 TakingHit(u8 i);
#else
static u8 TakingHit(u8 i){
    u8 s=game.fighter[i].state;
    return s==G_HIT||s==G_FALL||(s==G_KO&&game.reaction[i].phase!=5);
}
#endif
COMPOSITOR_LINK u8 dirty_top,dirty_bottom;
#include "scene_abi.h"
#include "main_abi.h"
#if SFA2_ASM_SCENE
extern void DamageRows(s8 y,u8 height);
#else
static void DamageRows(s8 y,u8 height){
    if(!height)return;
    s16 bottom=(s16)y+height,top=y;
    if(top<WALK_TOP)top=WALK_TOP;
    if(bottom>WALK_BOTTOM)bottom=WALK_BOTTOM;
    if(bottom<=top)return;
    if(top<dirty_top)dirty_top=top;
    if(bottom>dirty_bottom)dirty_bottom=bottom;
}
#endif
#if SFA2_ASM_SCENE
extern void Poses(void);
#else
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
            if(game_menu==1)Read(MENU_IDLE_SLOT+(u32)(frame_ids[i]&0x7fff)*14,d,14);
            else if(game_menu)memset(d,0,sizeof *d);
            else LoadFrameDescriptor(frame_ids[i],d);
            cached_ids[i]=frame_ids[i];
        }
        Actor *a=&actors[i];
        actions[i]=d->flags&7;
        u8 flip=actions[i]==0?left[i]:x[i]>x[1-i];
#if SFA2_PLAYABLE
        flip=left[i];actions[i]=game.fighter[i].state;
#endif
        a->width=d->width;a->height=d->height;
        a->address=(u32)d->graphics[0]|((u32)d->graphics[1]<<8)|((u32)d->graphics[2]<<16);
        if(flip)a->address+=(u16)(a->width/2)*a->height;
        /* Slot 1 holds normal colors, or alternate colors for a mirror match. */
        if(i&&game_menu!=1)a->address+=ALTERNATE_GRAPHICS_DELTA;
        u16 bounds_index=d->bounds_index+(flip?((a->height+7)>>3):0);
        walk_vertical_flip[i]=game.fighter[i].state==G_THROWN&&game.fighter[i].hit_done;
        /* Include order in both buffer histories: an order-only change must
         * repaint overlapping pixels even when neither pose has moved. */
        u16 graphics_id=(frame_ids[i]<<1)|flip|(walk_first_actor?0x4000:0)|(walk_vertical_flip[i]?0x8000:0);
        if(bounds_ids[i]!=graphics_id){
            if(a->height)Read((game_menu==1?MENU_IDLE_BOUNDS:WALK_BOUNDS_OFFSET)+(u32)bounds_index*16,bounds[2][i],(u16)a->height*2);
            if(walk_vertical_flip[i])for(u8 y=0;y<a->height/2;y++)for(u8 edge=0;edge<2;edge++){
                u8 swap=bounds[2][i][y][edge];bounds[2][i][y][edge]=bounds[2][i][a->height-1-y][edge];bounds[2][i][a->height-1-y][edge]=swap;
            }
            bounds_ids[i]=graphics_id;
        }
        /* Preserve the original idle pivot when tight frame crops vary. */
        static const u8 preview_anchors[] PROGMEM=SFA2_SELECT_PREVIEW_ANCHORS;
        u8 preview=game_menu==1&&!i;
        s16 px=(preview?pgm_read_byte(preview_anchors+game_player):(s16)x[i]+16)
            -a->width/2+(flip?-d->draw_x:d->draw_x);
        if(!preview){
            if(px<0)px=0;
            if(px>160-a->width)px=160-a->width;
        }
        a->x=px&~1;
        /* SNES upside-down pieces use a -128-source-pixel origin bias.
         * Reflect the artwork about that pivot, not about the floor. */
        a->y=walk_vertical_flip[i]?WALK_FEET-8-WALK_HEIGHT*5/7-d->draw_y:WALK_FEET-a->height+d->draw_y;
#if SFA2_PLAYABLE
        a->y-=game.fighter[i].lift;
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
        if(FighterIdentity(i)!=2&&((game.fighter[i].state==G_KO&&game.reaction[i].phase==5)||
           (game.fighter[i].state==G_DOWNED&&game.reaction[i].phase==1)))
            if(a->y+a->height>WALK_FEET)a->y=WALK_FEET-a->height;
        if(game_menu){
            if(game_menu>=2)a->width=a->height=0;
            else if(i){
#if SFA2_FULL_ROSTER
                u8 cell=game_player,columns=6;
#else
                u8 cell=game_player-(game_player>5)-(game_player>14),columns=SELECT_COLUMNS;
#endif
                a->x=2+(cell%columns)*14;a->y=88+(cell/columns)*13;
            }
            else a->y+=116-WALK_FEET;
        }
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
        dirty_effect[i]=history_camera[back-61]!=camera||
            memcmp(&effect_history[back-61][i],&effects[i],sizeof(EffectSprite))||
            memcmp(&effect_history[back-61][i+2],&effects[i+2],sizeof(EffectSprite));
        if(dirty_effect[i])for(u8 slot=i;slot<4;slot+=2){
            if(effects[slot].width)DamageRows(effects[slot].top,PROJECTILE_HEIGHT);
            if(effect_history[back-61][slot].width)DamageRows(effect_history[back-61][slot].top,PROJECTILE_HEIGHT);
        }
#endif
    }
    banner_dirty=history_banner[back-61]!=banner||history_slide[back-61]!=banner_slide||
        (history_banner[back-61]&&history_camera[back-61]!=camera);
    if(banner_dirty)DamageRows(banner_y,24);
    if(!game_menu)DamageRows(20,5);
    if(history_bg[back-61]!=super_bg){dirty_top=WALK_TOP;dirty_bottom=WALK_BOTTOM;}
}
#endif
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
    Read(scene_background+offset,row,bytes);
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
        u32 address=a->address+(u16)sprite_y*(a->width/2)+(u8)(left-origin);
        AudioBlit(address,row+(u8)(left-start),n);
    }
#if SFA2_PLAYABLE
    {
        for(u8 i=0;i<4;i++){
            EffectSprite *e=&effects[i];
            if(!e->width||line<e->top||line>=e->top+PROJECTILE_HEIGHT)continue;
            u8 x=(e->x+row_shift)/2,right=x+e->width/2;
            u8 left=x>start?x:start;if(right>end)right=end;
            if(right<=left)continue;
            u32 base=e->face&8?SPARK_SLOT:selected_fighters[i].projectile;
            u32 address=base+(u16)(e->face&7)*192+(u16)(line-e->top)*12+(u8)(left-x)+e->skip/2;
            AudioBlit(address,row+(u8)(left-start),right-left);
        }
    }
#endif
    if(banner&&(u8)(line-banner_y)<24){
        u16 first=(u16)start*2,last=(u16)end*2;
        u16 view=camera+row_shift;
        if(first<view)first=view;
        if(last>view+160)last=view+160;
        s16 x=BannerX(banner_slide);
        s16 right=x+96,left=x>(s16)first?x:first;
        if(right>(s16)last)right=last;
        if(right>left)AudioBlit(BANNER_OFFSET+(u16)(banner-1)*1152+(u16)(line-banner_y)*48+(left-x)/2,row+(left-(u16)start*2)/2,(right-left)/2);
    }
    if((u8)(line-20)<5)for(u8 i=0;i<2;i++)if(hud_combo[i]){
        u8 origin=(camera+row_shift)/2+(i?72:4),left=origin>start?origin:start;
        u8 right=origin+4;if(right>end)right=end;
        if(right>left)AudioBlit(COMBO_SLOT+(u16)hud_combo[i]*20+(line-20)*4+left-origin,
            row+left-start,right-left);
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
    if(history_bg[back-61]!=super_bg){
        if(super_bg>=2){Span(60,140);line++;return;}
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
        for(u8 i=0;i<4;i++){
            u8 side=i&1;
            EffectSprite *now=&effects[i],*old=&effect_history[back-61][i];
            if(!dirty_effect[side])continue;
            if(now->width&&line>=now->top&&line<now->top+PROJECTILE_HEIGHT){
                u8 x=(now->x+row_shift)/2;
                if(x<lo[side])lo[side]=x;
                u8 right=x+now->width/2;if(right>hi[side])hi[side]=right;
            }
            if(old->width&&line>=old->top&&line<old->top+PROJECTILE_HEIGHT){
                u8 x=(old->x+old_shift)/2;
                if(x<lo[side])lo[side]=x;
                u8 right=x+old->width/2;if(right>hi[side])hi[side]=right;
            }
        }
    }
#endif
    if(!game_menu&&(u8)(line-20)<5){
        u8 origin=(camera+row_shift)/2,old=(history_camera[back-61]+old_shift)/2;
        if(origin<lo[0])lo[0]=origin;
        if(old<lo[0])lo[0]=old;
        if(origin+80>hi[0])hi[0]=origin+80;
        if(old+80>hi[0])hi[0]=old+80;
    }
    /* Sliding alternating rows affect only the 160x24 announcement band.
     * damage in the normal actor spans rather than repainting the stage. */
    if(banner_dirty&&(u8)(line-banner_y)<24){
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
#if SFA2_ASM_SCENE
extern void ScanRows(void);
#else
static void ScanRows(void){
    u8 *p=walk_scanrows;
    u32 header=game_menu?BackgroundAddress(super_bg)+60:WALK_HUD_OFFSET;
    for(u8 y=0;y<SFA2_HUD_LINES;y++){
        *p++=header>>16;*p++=header>>8;*p++=header;
        header+=game_menu?200:80;
    }
    u16 base=WALK_TOP*200;
    u8 bank=walk_front;
    for(u8 y=WALK_TOP;y<WALK_BOTTOM;y++){
        u16 address=base+(y<=WALK_FLOOR_START?base_scroll:RowCamera(camera,y))/2;
        *p++=bank;*p++=address>>8;*p++=address;
        base+=200;
    }
}
#endif
#if SFA2_ASM_SCENE
extern void Present(void);
#else
static void Present(void){
    /* History belongs to the completed back buffer. It is safe to prepare
     * while video repeats the old front; no shared scanout pointers change. */
    for(u8 i=0;i<2;i++){
        history[back-61][i]=current[i];

    }
#if SFA2_PLAYABLE
    memcpy(effect_history[back-61],effects,sizeof effects);
#endif
    history_bg[back-61]=super_bg;history_banner[back-61]=banner;
    history_slide[back-61]=banner_slide;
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
        Read(super_bg>=2&&super_bg!=253?BackgroundAddress(super_bg):0,walk_palette,16);
    walk_busy=1;
    __asm__ __volatile__(".global walk_publish_commit\nwalk_publish_commit:" ::: "memory");
    {
        u16 old=walk_front;walk_front=back;back=old;
        walk_shown[0]=x[0];walk_shown[1]=x[1];
        walk_shown[2]=left[0];walk_shown[3]=left[1];
        walk_shown[4]=frame;walk_shown[5]=camera;
        for(u8 i=0;i<2;i++)walk_actions[i]=actions[i];

        UpdatePalette();
    }
    ScanRows();walk_presentations++;
    if(walk_ready)FrameWindow();

    walk_busy=0;
    __asm__ __volatile__(".global walk_presented\nwalk_presented:");
    line=WALK_TOP;

}
#endif
/* Leave seven whole scanlines before active video for a complete work unit,
 * including reaction physics, pose bounds and both history copies.
 * The emulator deadline guard is checked across the full action sequence.
 * Interrupts stay enabled to preserve sync/controller service. */
#if SFA2_ASM_SCENE
extern u8 TimeForRow(void);
#else
static u8 TimeForRow(void){
    return sync_phase==0||sync_pulse<=(252-first_render_line-render_lines_count)||sync_pulse>=(252-first_render_line+8);
}
#endif
/* Error display reuses pose bounds before gameplay starts. Text and pixels
 * need neither SD assets nor SPI RAM. 160x64 monochrome = 1280 bytes. */
static const u8 error_font[36][5] PROGMEM={{126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,65,62},{127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},{0,65,127,65,0},{48,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},{127,2,12,2,127},{127,2,4,8,127},{62,65,65,65,62},{127,9,9,9,6},{62,65,81,33,94},{127,9,25,41,70},{70,73,73,73,49},{1,1,127,1,1},{63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},{3,4,120,4,3},{97,81,73,69,67},{62,81,73,69,62},{0,66,127,64,0},{66,97,81,73,70},{33,65,69,75,49},{24,20,18,127,16},{39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},{54,73,73,73,54},{6,73,73,41,30}};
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
    if(ReadJoypad(0)&BTN_SELECT)return;
    AudioStop();walk_error=1;memset(bounds,0,640);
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
        game_campaign=1;game_net_hold=128;GameOpenSelect();
    }else {
failed:
        NetworkError();
        NetworkClose();GameOpenTitle();
    }
    memset(&input_queue,0,sizeof input_queue);loaded_menu=255;
    /* Asset loading waits for VSYNC before replacing this status raster. */
}
#endif

#if SFA2_ASM_LOADER
extern void LoadingBar(u32 bytes);
#else
static void LoadingBar(u32 bytes){
    load_step=bytes/160+1;load_fraction=0;load_pixel=0;walk_load_bytes=0;
    memset(bounds,0,20);walk_error=255;
    SetRenderingParameters(FIRST_RENDER_LINE+SFA2_VISIBLE_HEIGHT/2,1);
}
#endif
#if SFA2_ASM_LOADER
extern u8 CopyDiskBank(u32 source,u32 address,u32 bytes);
#else
static u8 CopyDiskBank(u32 source,u32 address,u32 bytes){
    walk_load_bytes+=bytes;
    if(walk_error==254)return 0; /* Size-only loading plan; no disk/SPI transfer. */
    /* bounds[2] is inactive during loading and is rebuilt before drawing. */
    u8 *buffer=(u8 *)bounds+1024;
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
#endif
#if SFA2_ASM_LOADER
extern u8 LoadFighterBanks(void);
#else
static u8 LoadCombatBanks(void){
    u8 alternate=FighterIdentity(0)==FighterIdentity(1);
    if(walk_error!=254)loaded_menu=0;
    for(u8 slot=0;slot<2;slot++){
        u8 identity=FighterIdentity(slot);
        if(identity==loaded_fighters[slot]&&(!slot||loaded_alternate==alternate))continue;
        FighterDiskBank bank;Read(FIGHTER_DIRECTORY_SLOT+(u16)identity*16,&bank,sizeof bank);
        u8 result=CopyDiskBank(slot&&alternate?bank.alternate:bank.normal,WALK_SPRITE_OFFSET+(slot?ALTERNATE_GRAPHICS_DELTA:0),bank.bytes);
        if(result)return result;
        if(walk_error!=254){loaded_fighters[slot]=identity;if(slot)loaded_alternate=alternate;}
    }
    if(loaded_stage!=FighterIdentity(1)){
        u32 source;Read(FIGHTER_DIRECTORY_SLOT+(u16)FighterIdentity(1)*16+12,&source,4);
        u8 result=CopyDiskBank(source,WALK_BG_OFFSET,25600);
        if(!result)result=CopyDiskBank(source+25600,SUPER_BG_OFFSET,25600);
        u32 music[2];Read(MUSIC_DIRECTORY_SLOT+(u16)FighterIdentity(1)*8,music,8);
        if(!result)result=CopyDiskBank(music[0],MUSIC_SLOT,music[1]);
        if(result)return result;
        if(walk_error!=254)loaded_stage=FighterIdentity(1);

    }
    return 0;
}
static u8 LoadFighterBanks(void){
    FATFS *fs=(FATFS *)walk_cache;u8 *buffer=walk_cache+sizeof(FATFS);
    if(pf_mount(fs)!=FR_OK)return 1;
    if(pf_open("SFA2.UZE")!=FR_OK)return 3;
    if(fs->fsize!=61952UL+ARCHIVE_BYTES)return 4;
    u8 boot_end=BOOT_PLAN_COUNT;u32 boot_bytes=BOOT_RESIDENT_BYTES;
#ifdef BOOT_MENU_PLAN_END
    if(game_menu==1||game_menu==2){boot_end=BOOT_MENU_PLAN_END;boot_bytes=BOOT_MENU_RESIDENT_BYTES;}
#endif
    u8 boot_result=BootCopy(4,boot_end,boot_loaded);if(boot_result)return boot_result;
    /* A movie prefix may already extend beyond the menu banks. */
    if(walk_error!=254&&boot_loaded<boot_bytes)boot_loaded=boot_bytes;
    if(game_menu==2){
        u32 title=(u32)FIGHTER_COUNT*25600;
        u8 result=CopyDiskBank(SELECT_DISK_OFFSET+title,SELECT_BG_OFFSET+title,25600);
        if(!result&&walk_error!=254){loaded_menu=2;loaded_fighters[0]=255;}
        return result;
    }
    if(game_menu==1){
        if(menu_idle_dirty){
            u8 result=CopyDiskBank(ARCHIVE_MENU_IDLE,MENU_IDLE_SLOT,MENU_IDLE_BYTES);
#ifdef DIALOGUE_RESTORE_MUSIC_DISK
            if(!result)result=CopyDiskBank(DIALOGUE_RESTORE_MUSIC_DISK,DIALOGUE_MUSIC_FIRST_SLOT,DIALOGUE_RESTORE_MUSIC_BYTES);
#endif
            if(result)return result;
            if(walk_error!=254)menu_idle_dirty=0;
        }
        u8 result=CopyDiskBank(SELECT_DISK_OFFSET,SELECT_BG_OFFSET,(u32)FIGHTER_COUNT*25600);
        if(!result&&walk_error!=254){loaded_menu=1;loaded_fighters[0]=255;}
        return result;
    }
    if(game_menu==3){
        u16 pair=SceneKey();
        if(loaded_menu!=game_menu||loaded_versus!=pair){
            u8 result=game.match_over?0:CopyDiskBank(ARCHIVE_VERSUS_BASE+(u32)pair*25600,VS_BG_SLOT,25600);
            if(result)return result;
            if(!game.match_over){result=LoadCombatBanks();if(result)return result;}
            u16 entry=0;
            if(!game_mode)Read(DIALOGUE_SLOT+pair*2,&entry,2);
            u8 pages=entry>>8;
            if(pages){
#ifdef DIALOGUE_DIRECTORY_SLOT
                result=CopySceneBank((u8)entry,pages);
#else
                result=CopyDiskBank(DIALOGUE_DISK+((u32)((u8)entry-1)<<20),
                    game.match_over?SELECT_BG_OFFSET:MENU_IDLE_SLOT,
                    game.match_over?1048576UL:(u32)pages*25600);
#endif
                if(result)return result;
            }
            if(walk_error!=254){
                loaded_versus=pair;loaded_menu=game_menu;dialogue_pages=pages;
                game_prefight+=pages*300U;
                if(pages){
#ifdef DIALOGUE_MUSIC_FIRST_SLOT
                    menu_idle_dirty=1;
#endif
                    if(game.match_over)loaded_fighters[0]=loaded_fighters[1]=255;
                    else menu_idle_dirty=1;
                }
            }
        }
        return 0;
    }
    return LoadCombatBanks();
}
#endif
/* All disk reads for a normal match finish before its VS screen. */
static u8 CombatBanksReady(void){
    return !game_menu&&loaded_menu==3&&loaded_fighters[0]==FighterIdentity(0)&&
        loaded_fighters[1]==FighterIdentity(1)&&loaded_stage==FighterIdentity(1)&&
        loaded_alternate==(FighterIdentity(0)==FighterIdentity(1));
}
/* Asset transitions must not inflate the stack frame held during combat. */
static __attribute__((noinline)) void LoadSelectedAssets(void){
    HapticStop();WaitVsync(1);
    if(CombatBanksReady()){
        capture_input_enabled=0;AudioStop();walk_ready=0;
        while(sync_phase!=0);
        SetRenderingParameters(FIRST_RENDER_LINE,0);
        loaded_menu=0;walk_load_bytes=0;walk_error=0;
        goto scene_ready;
    }
    walk_load_count++;walk_load_bytes=0;
    capture_input_enabled=0;
    AudioStop();walk_ready=0;
    while(sync_phase!=0);
    SetRenderingParameters(FIRST_RENDER_LINE,0);
    EmulatorHint(EMU_HINT_SPEED, 1);
    walk_error=254;
    u8 result=LoadFighterBanks();
    if(!result){LoadingBar(walk_load_bytes);result=LoadFighterBanks();}
    EmulatorHint(EMU_HINT_SPEED, 0); /* Before audio, input capture and the network barrier. */
    if(!result){memset(bounds,255,20);load_pixel=160;}
    while(sync_phase!=0);
    SetRenderingParameters(FIRST_RENDER_LINE,0);walk_error=result;
    if(result){LoadError();for(;;)WaitVsync(1);}
scene_ready:
    FighterTableInvalidate();GameReloadFighters();
    cached_ids[0]=cached_ids[1]=bounds_ids[0]=bounds_ids[1]=65535;
    history_bg[0]=history_bg[1]=255;repaint_part=0;hud_opponent=255;
    memset(history_graphics,255,sizeof history_graphics);
    input_queue.tail=input_queue.head;
    work_skips=hud_defer=game_cpu_defer=0;
    GameSnapshot();while(hud_pending)HudRow();
    for(u8 pass=0;pass<2;pass++){
        Poses();line=WALK_TOP;while(line<WALK_BOTTOM)Row();Present();
    }
    SelectMusic();AudioStart();
    while(sync_phase!=0);
    FrameWindow();walk_ready=1;
    capture_input_enabled=1;
#if SFA2_NET
    if(game_menu!=2)NetworkFence(UM_BARRIER,game_menu);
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
    game_campaign=1;
    __asm__ __volatile__(".global walk_frontend\nwalk_frontend:" ::: "memory");
    u8 result=Load();
    walk_error=result;
    if(walk_error){LoadError();for(;;)WaitVsync(1);}
#if SFA2_PLAYABLE
    GameOpenTitle();game.previous[0]=GameController(ReadJoypad(0));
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
    AudioRefill();
    FrameWindow();
    walk_ready=1;
#if SFA2_PLAYABLE
    /* Register only after loading/initial composition; no startup backlog.
     * The kernel calls this after ReadControllers and audio's vsync service. */
    capture_input_enabled=1;
#else
    last_tick=VideoTick();
#endif
    u8 poses_pending=1;
    for(;;){
        AudioRefill(); /* Fill before a whole-field wait as well as after it. */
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
            }else Rows();
        }
    }
}




