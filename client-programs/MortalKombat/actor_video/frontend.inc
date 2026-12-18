/* Visual frontend uses temporary SPI assets; combat overwrites them on entry. */
#include "front_assets.h"
#include "front_compact.h"
#include "cold_cache.h"
#if MK_NET
#include "network_front_assets.h"
#endif
volatile u8 mk_front_state=1; /* 1 title, 2 selecting, 3 one ready, 4 done */
volatile u16 mk_front_tick,mk_front_image,mk_front_presentations;
static u8 challenger_pending;
static u8 unlock_step;
volatile u8 mk_select_reveal;
volatile u8 mk_select_ready;
volatile u8 mk_continue_count;
static u16 corner_key=65535;
static u8 corner_bank=61;
#define FRONT_BLACK_ROW (63UL*65536+11000)
static u16 FrontMenuIndex(void){
    u8 n=mk_unlocked?10:7;
    return (mk_unlocked?MK_BONUS_MENU_START:0)+(!mk_game_mode?mk_fighter[0]:n+mk_fighter[0]*n+mk_fighter[1])*2+(mk_front_tick&1);
}
static u8 FrontMenuImage(void){u8 id;Read(MK_MENU_IDS_DISK+FrontMenuIndex(),&id,1);return id;}
static void FrontShow(u16 id){
    u32 a=(u32)FrontPage(FrontPageIndex(id))<<8;u8 *p=walk_scanrows;
    u8 selecting=mk_front_state==2||mk_front_state==3;
    if(selecting){
        u8 phase=(mk_front_tick/12)%4,p2=mk_game_mode?mk_fighter[1]:10;
        u16 key=((u16)mk_fighter[0]*11+p2)*4+phase;
        if(key!=corner_key){
            corner_bank=corner_bank==61?62:61;
            for(u8 y=0;y<80;y++){
                /* Scanout shares SPI: reserve time for both reads and the write. */
                AudioBusWait(160);walk_busy=1;
                for(u8 i=0;i<2;i++)Read(MK_CORNER_BASE+((u16)(i?p2:mk_fighter[0])*8+phase*2+i)*3200UL+(u16)y*40,row+i*40,40);
                SpiRamWriteFrom(corner_bank,(u16)y*80,row,80);
                walk_busy=0;
                if(!(y&7))AudioService();
            }
            corner_key=key;
        }
    }
    while(sync_phase!=0);walk_busy=1;
    Read((u16)FrontPalette(id)*16,walk_palette,16);
    u32 corners=selecting?(u32)corner_bank*65536:0;
    for(u8 y=0;y<128;y++){
        if(y==48&&corners)a=corners;
        u32 visible=((y&7)<mk_select_reveal)?FRONT_BLACK_ROW:a;
#if MK_NET
        if(selecting&&mk_net_requested&&y>=112)
            visible=MK_NET_STRIPS+((u16)network.player*4+mk_select_ready)*1280UL+(u16)(y-112)*80;
#endif
        *p++=visible>>16;*p++=visible>>8;*p++=visible;a+=80;
    }
    *p++=0;*p++=0;*p=0;
    mk_front_image=id;walk_busy=0;
    /* Composition can wait across a field; refill before the caller waits again. */
    AudioService();
}
/* Shrinking horizontal shutters reveal the whole select screen together.
   Only scanout addresses change; portraits and miniatures need no copies. */
static void FrontSelectReveal(u16 id){
    while(sync_phase!=0);
    Read((u16)FrontPalette(id)*16,walk_palette,16);
    u8 black=0;while(black<15&&walk_palette[black])black++;
    memset(row,black*17,80);SpiRamWriteFrom(63,11000,row,80);
    for(mk_select_reveal=8;mk_select_reveal;mk_select_reveal--){
        while(sync_phase!=0);FrontShow(id);
        walk_ready=1;SetRenderingParameters(FIRST_RENDER_LINE,WALK_HEIGHT);
        __asm__ __volatile__(".global mk_select_reveal_presented\nmk_select_reveal_presented:" ::: "memory");
        for(u8 i=0;i<4;i++){WaitAudioField();}
    }
    while(sync_phase!=0);FrontShow(id);
}
static u8 FrontMove(u8 fighter,u16 edge){
    if(mk_unlocked){
        static const u8 rows[10] PROGMEM={0,1,7,2,3,8,4,5,6,9};
        u8 cell=0;while(pgm_read_byte(rows+cell)!=fighter)cell++;
        if(edge&BTN_LEFT)cell=cell/5*5+(cell%5+4)%5;
        if(edge&BTN_RIGHT)cell=cell/5*5+(cell%5+1)%5;
        if(edge&(BTN_UP|BTN_DOWN))cell=(cell+5)%10;
        if(cell==9){
            if(edge&BTN_LEFT)cell=8;
            else if(edge&BTN_RIGHT)cell=5;
            else cell=8;
        }
        return pgm_read_byte(rows+cell);
    }
    static const u8 left[7] PROGMEM={3,0,1,2,6,4,5};
    static const u8 right[7] PROGMEM={1,2,3,0,5,6,4};
    static const u8 vertical[7] PROGMEM={4,4,6,6,1,2,2};
    if(edge&BTN_LEFT)return pgm_read_byte(&left[fighter]);
    if(edge&BTN_RIGHT)return pgm_read_byte(&right[fighter]);
    if(edge&(BTN_UP|BTN_DOWN))return pgm_read_byte(&vertical[fighter]);
    return fighter;
}
static void FrontEnd(void){
    u16 last[2]={ReadJoypad(0),ReadJoypad(1)};
    if(mk_front_state<1)mk_front_state=1;
    for(u8 i=0;i<2;i++)if(mk_fighter[i]==9)mk_fighter[i]=6;
    mk_front_tick=0;
    mk_select_ready=mk_front_state==3?1:0; /* A late challenger keeps P1's fighter. */
    corner_key=65535;
    mk_select_reveal=0;
    AudioMusic(mk_front_state<2?MK_TITLE_MUSIC:MK_SELECT_MUSIC);AudioService();AudioClearUnderflows();
    while(sync_phase!=0);
    u16 first=mk_front_state==1?(mk_title_choice*3+mk_difficulty)*16:FrontMenuImage();
    if(mk_front_state>=2)FrontSelectReveal(first);else FrontShow(first);
    walk_ready=1;SetRenderingParameters(FIRST_RENDER_LINE,WALK_HEIGHT);ClearVsyncFlag();
    __asm__ __volatile__(".global mk_front_ready\nmk_front_ready:" ::: "memory");
    while(mk_front_state<4){
        if(challenger_pending){
            while(sync_phase!=0);FrontShow(MK_CHALLENGER_IMAGE);AudioEffect(4);
            __asm__ __volatile__(".global mk_challenger_ready\nmk_challenger_ready:" ::: "memory");
            for(u8 i=0;i<60;i++){WaitAudioField();}
            last[0]=ReadJoypad(0);last[1]=ReadJoypad(1);challenger_pending=0;
        }
        WaitAudioField();
        u16 keys[2]={ReadJoypad(0),ReadJoypad(1)};
#if MK_NET
        if(mk_net_requested&&mk_front_state>=2){
            /* Settle each menu input before applying edges. Both peers leave
               selection on the same frame, even with prediction or a lost reply. */
            if(NetworkExchange(keys[0]))NetworkSettle();
            if(mk_net_failed){NetworkClose();mk_front_state=1;}
            else memcpy(keys,mk_net_keys,sizeof keys);
        }
#endif
        u16 edge0=keys[0]&~last[0],edge1=keys[1]&~last[1];
        last[0]=keys[0];last[1]=keys[1];
        u8 old=mk_front_state;
        if(old>=2&&!mk_game_mode&&(edge1&BTN_START)){
            mk_game_mode=1;challenger_pending=1;continue;
        }
        if(old==1){
            u16 edge=edge0|edge1;
            static const u16 code[7] PROGMEM={BTN_DOWN,BTN_UP,BTN_LEFT,BTN_LEFT,BTN_A,BTN_RIGHT,BTN_DOWN};
            u8 consume=0;
            if(edge){
                if(edge==pgm_read_word(code+unlock_step)){
                    consume=edge==BTN_A;
                    if(++unlock_step==7){mk_unlocked=1;unlock_step=0;mk_title_choice=0;edge=0;consume=1;AudioEffect(4);}
                }else unlock_step=edge==BTN_DOWN?1:0;
            }
            if(edge&BTN_UP)mk_title_choice=(mk_title_choice+2)%3;
            if(edge&BTN_DOWN)mk_title_choice=(mk_title_choice+1)%3;
            if(!mk_title_choice){if(edge&BTN_LEFT)mk_difficulty=(mk_difficulty+2)%3;if(edge&BTN_RIGHT)mk_difficulty=(mk_difficulty+1)%3;}
            if(!consume&&(edge&(BTN_START|BTN_A))&&mk_title_choice<2+MK_NET){
                mk_game_mode=mk_title_choice==1;mk_front_state=2;unlock_step=0;
#if MK_NET
                mk_net_requested=mk_title_choice==2;
                if(mk_net_requested){
                    mk_unlocked=0;mk_front_state=1;
                    FrontShow(MK_NET_WAIT_IMAGE);
                    if(NetworkMatch())mk_front_state=2;else NetworkClose();
                    last[0]=last[1]=BTN_START|BTN_A;
                }
#endif
            }
            if(++mk_front_tick>=MK_TITLE_COUNT*8)mk_front_tick=0;
        }else{
            mk_front_tick++;
            for(u8 player=0;player<=mk_game_mode;player++){
                u16 edge=player?edge1:edge0;u8 bit=1<<player;
                if(edge&BTN_B){
                    if(mk_select_ready&bit)mk_select_ready&=~bit;
                    else if(!mk_select_ready)mk_front_state=1;
                }else if(!(mk_select_ready&bit)){
                    u8 chosen=FrontMove(mk_fighter[player],edge);
                    if(chosen!=mk_fighter[player])AudioEffect(3);
                    mk_fighter[player]=chosen;
                    if(edge&(BTN_A|BTN_START)){
                        mk_select_ready|=bit;
                        AudioEffect(chosen<7?MK_NAME_SFX_BASE+chosen:4);
                    }
                }
            }
            if(mk_front_state!=1){
                mk_front_state=mk_select_ready?(mk_select_ready==(mk_game_mode?3:1)?4:3):2;
                if(mk_front_state==4&&!mk_game_mode)mk_fighter[1]=(mk_fighter[0]+1+mk_front_tick%6)%7;
            }
        }
#if MK_NET
        if(mk_net_requested&&mk_front_state==1)NetworkClose();
#endif
        if(old!=mk_front_state){
            mk_front_tick=0;
            if(old==1||mk_front_state==1){mk_select_ready=0;AudioEffect(mk_front_state==1?5:4);}
        }
        if(mk_front_state==4)break;
        AudioMusic(mk_front_state<2?MK_TITLE_MUSIC:MK_SELECT_MUSIC);
        u16 id;
        if(mk_front_state==1)id=(mk_title_choice*3+mk_difficulty)*16+mk_front_tick/8;
        else id=FrontMenuImage();
        if(old==1&&mk_front_state==2)FrontSelectReveal(id);
        while(sync_phase!=0);
        FrontShow(id);mk_front_presentations++;
        __asm__ __volatile__(".global mk_front_presented\nmk_front_presented:" ::: "memory");
    }
    /* Finish P2's name before the synchronous graphics reload pauses audio. */
    while(mk_sfx!=255){WaitAudioField();}
    WaitAudioField();WaitAudioField();
    while(sync_phase!=0);
    SetRenderingParameters(FIRST_RENDER_LINE,0);walk_ready=0;
}

/* Scroll native portraits directly through scanout; no per-frame SPI copies. */
volatile u16 mk_battle_tick;
/* Measured native campaign order (probe_campaign_arenas.py).
 * Internal arena IDs differ from the source game's native ordering. */
static const u8 campaign_stages[12] PROGMEM={0,3,4,2,5,1,0,3,4,1,1,1};
static const u16 battle_centers[12] PROGMEM={390,363,335,308,280,253,225,189,161,134,92,55};
static void ShowBattlePlan(void){
    if(mk_game_mode)return;
    mk_stage=pgm_read_byte(&campaign_stages[mk_ladder_match]);
    AudioRead(MK_BATTLE_CACHE,walk_palette,16);
    mk_endurance_leg=0;
    mk_fighter[1]=mk_ladder_match<6?pgm_read_byte(&mk_ladder[mk_fighter[0]][mk_ladder_match]):mk_ladder_match==6?mk_fighter[0]:EnduranceMatch()?EnduranceOpponent(0):mk_ladder_match==10?7:8;
    u16 center=pgm_read_word(&battle_centers[mk_ladder_match]),marker_y=center-10;
    u16 stop=center>96?center-96:0;if(stop>MK_BATTLE_HEIGHT-128)stop=MK_BATTLE_HEIGHT-128;
    for(u8 y=0;y<20;y++){
        Read(MK_BATTLE_CACHE+16+(marker_y+y)*80UL,row,80);
        Read(MK_BATTLE_MARKER_SLOT+(u16)y*10,row+11,10);
        SpiRamWriteFrom(63,(u16)y*80,row,80);AudioService();
    }
    mk_battle_tick=0;u16 last=ReadJoypad(0);
    while(mk_battle_tick<420){
        AudioService();while(sync_phase!=0);
        walk_busy=1;u8 *p=walk_scanrows;
        u16 scroll=mk_battle_tick<45?0:mk_battle_tick-45;
        if(scroll>stop)scroll=stop;
        for(u8 y=0;y<128;y++){
            u16 source_y=y+scroll;
            u32 a=source_y>=marker_y&&source_y<marker_y+20?63UL*65536+(source_y-marker_y)*80UL:MK_BATTLE_CACHE+16+source_y*80UL;
            *p++=a>>16;*p++=a>>8;*p++=a;
        }
        *p++=0;*p++=0;*p=0;walk_busy=0;
        walk_ready=1;SetRenderingParameters(FIRST_RENDER_LINE,WALK_HEIGHT);
        __asm__ __volatile__(".global mk_battle_presented\nmk_battle_presented:" ::: "memory");
        WaitAudioField();mk_battle_tick++;
        if(ReadJoypad(1)&BTN_START){mk_game_mode=1;challenger_pending=1;break;}
        u16 keys=ReadJoypad(0),edge=keys&~last;last=keys;
        if(edge&(BTN_START|BTN_A))break;
    }
    while(sync_phase!=0);SetRenderingParameters(FIRST_RENDER_LINE,0);walk_ready=0;
}

#include "continue_font.h"
static void ContinueText(u8 x,u8 y,const u8 *text,u8 digit){
    u8 scale=text?1:2;
    for(u8 r=0;r<12*scale;r++){
        AudioBusWait(160);SpiRamReadInto(63,(u16)(y+r+2)*80,row,80);
        for(u8 n=0;n<20;n++){
            u8 ch=text?pgm_read_byte(text+n):digit;
            if(ch==254)break;
            if(ch!=255){u8 bits;TableRead(MK_EFFECTS_SLOT,256*12UL,(u16)ch*12+r/scale,&bits,1);
                for(u8 k=0;k<8*scale;k++)if(bits&(128>>(k/scale)))HudPixel(x+n*8+k,0);
            }
            if(!text)break;
        }
        AudioBusWait(80);SpiRamWriteFrom(63,(u16)(y+r+2)*80,row,80);AudioService();
    }
}
static void ContinueBackground(void){
    for(u8 y=0;y<128;y++){
        AudioBusWait(160);ReadScene(y);
        SpiRamWriteFrom(63,(u16)y*80,row,80);AudioService();
    }
}
static u8 ContinueScreen(void){
    mk_front_state=5;
    u8 player=mk_game_mode&&mk_round_winner<2?1-mk_round_winner:0;
    u16 last=ReadJoypad(player);u8 accepted=0;
    for(mk_continue_count=9;mk_continue_count<10;mk_continue_count--){
        /* Keep the published defeat frame untouched; compose into scratch. */
        ContinueBackground();
        ContinueText(48,26,mk_continue_label0,0);ContinueText(36,96,mk_continue_label1,0);
        ContinueText(72,52,0,mk_continue_count);
        while(sync_phase!=0);PauseRows(63);
        __asm__ __volatile__(".global mk_continue_ready\nmk_continue_ready:" ::: "memory");
        for(u8 field=0;field<60;field++){
            WaitAudioField();
            u16 keys=ReadJoypad(player),edge=keys&~last;last=keys;
            if(edge&BTN_START){accepted=1;goto done;}
        }
    }
    ContinueBackground();
    ContinueText(44,56,mk_continue_label2,0);
    __asm__ __volatile__(".global mk_gameover_ready\nmk_gameover_ready:" ::: "memory");
    for(u8 field=0;field<120;field++){WaitAudioField();}
done:
    while(sync_phase!=0);walk_ready=0;SetRenderingParameters(FIRST_RENDER_LINE,0);
    return accepted;
}

/* Hold the final victory scene until a fresh Start press. The resident font
 * supplies a completion card without another asset load. */
static void __attribute__((always_inline)) CampaignComplete(void){
    static const u8 title[] PROGMEM={21,17,22,19,16,10,15,12,16,21,255,23,14,11,21,17,19,254};
    mk_front_state=6;ContinueBackground();
    ContinueText(12,36,title,0);ContinueText(36,96,mk_continue_label1,0);
    while(sync_phase!=0);PauseRows(63);
    u8 last=ReadJoypad(0)&BTN_START;
    __asm__ __volatile__(".global mk_campaign_complete\nmk_campaign_complete:" ::: "memory");
    for(;;){WaitAudioField();u8 keys=ReadJoypad(0)&BTN_START;if(keys&&!last)break;last=keys;}
}

/* Shared original portraits and red MK names; one composed frame in bank 63. */
volatile u8 mk_versus_tick;
static void BuildVersus(void){
    Read(MK_VS_PALETTE,row,16);SpiRamWriteFrom(63,10240,row,16);
    for(u8 y=0;y<128;y++){
        memset(row,0,80);
        if(y>=20&&y<84)for(u8 i=0;i<2;i++)Read(MK_VS_PORTRAITS_AT(mk_fighter[i]%10)+(u16)(y-20)*28,row+(i?48:4),28);
        if(y>=92&&y<102)for(u8 i=0;i<2;i++)Read(MK_VS_NAMES_AT(mk_fighter[i]%10)+(u16)(y-92)*33,row+(i?47:0),33);
        if(y>=44&&y<60)Read(MK_VS_WORD+(u16)(y-44)*8,row+36,8);
        if(y==12||y==109)memset(row+4,0xff,72);
        SpiRamWriteFrom(63,(u16)y*80,row,80);
        if(!(y&7))AudioService();
    }
}
static void ShowVersus(void){
    Read(63UL*65536+10240,walk_palette,16);
    u8 *p=walk_scanrows;u16 a=0;
    for(u8 y=0;y<128;y++){*p++=63;*p++=a>>8;*p++=a;a+=80;}
    *p++=0;*p++=0;*p=0;
    AudioMusic(mk_stage%3);AudioService();AudioClearUnderflows();
    u16 last=ReadJoypad(0)|ReadJoypad(1);mk_versus_tick=0;
    while(sync_phase!=0);walk_ready=1;SetRenderingParameters(FIRST_RENDER_LINE,WALK_HEIGHT);ClearVsyncFlag();
    __asm__ __volatile__(".global mk_versus_ready\nmk_versus_ready:" ::: "memory");
    while(mk_versus_tick<90){
        WaitAudioField();mk_versus_tick++;
        if(!mk_game_mode&&(ReadJoypad(1)&BTN_START)){mk_game_mode=1;challenger_pending=1;break;}
        u16 keys=ReadJoypad(0)|ReadJoypad(1),edge=keys&~last;last=keys;
        if(edge&(BTN_START|BTN_A))break;
    }
    while(sync_phase!=0);SetRenderingParameters(FIRST_RENDER_LINE,0);walk_ready=0;
    Read(0,walk_palette,16);
    if(mk_roster[0]==9||mk_roster[1]==9)walk_palette[14]=56;
}

