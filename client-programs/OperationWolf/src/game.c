/* Native first-stage simulation, derived from the supplied SMS instructions.
 * Source control flow is compiled C; there is no runtime Z80 opcode decoder.
 */
#include "game.h"
#include <string.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#define FLASH PROGMEM
#define GET(p) pgm_read_byte(p)
WolfGame wolf_game;
#define game (&wolf_game)
#define BIND_GAME(state) ((void)(state))
#else
#define FLASH
#define GET(p) (*(p))
static WolfGame *game;
#define BIND_GAME(state) (game=(state))
#endif
#ifdef WOLF_ASM
#define CORE_STATE __attribute__((used,externally_visible))
#else
#define CORE_STATE static
#endif
CORE_STATE struct {uint8_t a,f,b,c,d,e,h,l,sp;uint16_t ix,iy;} cpu;
static uint16_t stack[16] __attribute__((unused));
CORE_STATE uint8_t secondary_sprites;
CORE_STATE uint8_t interval_render=1;
#define BC (((uint16_t)b<<8)|c)
#define DE (((uint16_t)d<<8)|e)
#define HL (((uint16_t)h<<8)|l)
#define AF (((uint16_t)a<<8)|f)
#define IX ix
#define IY iy
#undef SP
#define SP sp
#define M(x) (game->ram[(x)-0xc000])
static void __attribute__((unused)) set_damage(uint8_t value,uint8_t kind){
    if(!game->coop){M(0xc105)=value;return;}
    if(kind==1)return; /* Source clamp following the same damage event. */
    uint8_t delta=value-M(0xc105),p=game->weapon_owner;
    if(kind!=2){
        p=game->hurt_turn&1;if(game->damage[p]>=27)p^=1;
        game->hurt_turn=p^1;
    }
    uint8_t damage=game->damage[p]+delta;
    game->damage[p]=damage>27?27:damage;
    M(0xc105)=game->damage[0]<game->damage[1]?game->damage[0]:game->damage[1];
}
static void __attribute__((unused)) heal(void){
    if(game->coop){
        uint8_t *v=game->damage+game->weapon_owner;*v=*v<5?0:*v-5;
        M(0xc105)=game->damage[0]<game->damage[1]?game->damage[0]:game->damage[1];
    }else M(0xc105)=M(0xc105)<5?0:M(0xc105)-5;
    M(0xc106)=1;
}
static void swap_grenade(void){
    for(uint8_t i=0;i<7;i++){
        uint16_t address=i<5?0xc11a+i:0xc143+i-5;
        uint8_t value=M(address);M(address)=game->second_grenade[i];game->second_grenade[i]=value;
    }
}
#include "game_rom.inc"
#include "game_initial.h"
#include "game_stages.h"
static inline uint8_t rb(uint16_t address){
    if(address>=0xc000&&address<0xc000+WOLF_RAM_BYTES)return M(address);
    return rom_byte(address);
}
static inline void wb(uint16_t address,uint8_t value){
    if(address>=0xc000&&address<0xc000+WOLF_RAM_BYTES)M(address)=value;
    else if(address<0xfffc){game->fault=3;game->fault_address=address;}
}
static inline __attribute__((always_inline)) uint16_t rw(uint16_t address){
    if(address>=0xc000&&address<0xc000+WOLF_RAM_BYTES-1)
        return M(address)|((uint16_t)M(address+1)<<8);
    if((address&255)==255)return rb(address)|((uint16_t)rb(address+1)<<8);
    const uint8_t *p=rom_pointer(address);
    return p?GET(p)|((uint16_t)GET(p+1)<<8):0;
}
static inline __attribute__((always_inline)) void ww(uint16_t address,uint16_t value){
    if(address>=0xc000&&address<0xc000+WOLF_RAM_BYTES-1){M(address)=value;M(address+1)=value>>8;}
    else{wb(address,value);wb(address+1,value>>8);}
}
static inline uint8_t sz(uint8_t value){return (value?0:64)|(value&128);}
#ifdef WOLF_ASM
#include "game_api.inc"
#else
#include "game_native.inc"
#endif

static uint16_t getw(uint16_t address){return M(address)|((uint16_t)M(address+1)<<8);}
static void putw(uint16_t address,uint16_t value){M(address)=value;M(address+1)=value>>8;}
static void column(void){
    uint16_t name=getw(0xc083),data=getw(0xc085),base=getw(0xc08c);
    if(M(0xc082)&128){
        name-=2;if(name<0x3800)name=0x383e;
        M(0xc08f)=(M(0xc08f)-1)&127;
        data-=18;if(data<base)data=base+0x8ee;
    }else{
        name+=2;if(name>=0x3840)name=0x3800;
        M(0xc08f)=(M(0xc08f)+1)&127;
        data+=18;if(data>=base+0x900)data=base;
    }
    putw(0xc083,name);putw(0xc085,data);
}
static void camera(void){
    if(!M(0xc080)){
        uint8_t reverse=!M(0xc05a)&&(M(0xc102)==0||M(0xc102)>=4);
        uint16_t base=0x86f6+(uint16_t)(M(0xc05a)?6:M(0xc102))*0x900;
        putw(0xc103,0);M(0xc080)=1;M(0xc082)=reverse?255:1;M(0xc08f)=reverse?127:0;
        putw(0xc083,M(0xc05a)?0x3800:(reverse?0x383e:0x3802));putw(0xc08c,base);putw(0xc085,base+(reverse?0x8ee:0));
        for(uint8_t i=0;i<32;i++)column();
        M(0xc128)=M(0xc129)=1;return;
    }
    if(M(0xc05a)||++M(0xc081)<5){
        if(M(0xc128))M(0xc128)=0;
        else if(M(0xc1ab))M(0xc1ab)=0;
        else if(M(0xc106))M(0xc106)=0;
        return;
    }
    M(0xc081)=0;putw(0xc103,getw(0xc103)+((M(0xc082)&128)?-1:1));
    if(!(M(0xc103)&7))column();
}
static void graphics_transition(void){
    if(!M(0xc1f5))return;
    if(!M(0xc1f6)){
        M(0xc1f6)=1;M(0xc1f7)=M(0xc1f8)=M(0xc1ff)=0;
        if((M(0xc102)==1&&M(0xc136))||(M(0xc102)==5&&M(0xc130))){
            putw(0xc1f9,M(0xc102)==1?0x7000:0x8800);
            M(0xc06f)=M(0xc102)==1?42:40;M(0xc053)=6;M(0xc054)=7;return;
        }
        static const uint8_t counts[7] FLASH={37,36,36,34,16,16,34};
        M(0xc06f)=GET(counts+(M(0xc05a)?6:M(0xc102)));M(0xc1fe)++;
        M(0xc070)=M(0xc1fe)&1;
        putw(0xc1f9,M(0xc070)?0xcc00:getw(0xc1fc));
    }else{
        putw(0xc1f9,getw(0xc1f9)+128);
        if(++M(0xc1ff)>=M(0xc06f)){
            M(0xc1f6)=M(0xc1f5)=M(0xc1ff)=M(0xc073)=0;
        }else putw(0xc1f7,getw(0xc1f7)+128);
    }
}
static const uint16_t weapon_address[10] FLASH={0xc116,0xc118,0xc119,0xc1b0,0xc1b2,0xc1b3,0xc1a8,0xc1a9,0xc1aa,0xc1ab};
static uint16_t weapon_at(uint8_t i){
#ifdef __AVR__
    return pgm_read_word(weapon_address+i);
#else
    return weapon_address[i];
#endif
}
static void swap_weapon(void){
    for(uint8_t i=0;i<10;i++){
        uint16_t at=weapon_at(i);uint8_t value=M(at);
        M(at)=game->second_weapon[i];game->second_weapon[i]=value;
    }
}
void WolfGameJoin(WolfGame *state,uint8_t previous_players){
    BIND_GAME(state);
    if(state->coop)return;
    state->damage[previous_players==2]=M(0xc105);state->coop=1;
    if(previous_players==2){
        swap_weapon();swap_grenade();
        memset(&M(0xc234),192,12);memset(&M(0xc2e8),0,24);
        state->second_buttons=state->previous_buttons;state->previous_buttons=0;
    }
    M(0xc105)=0;
}
void WolfGameInit(WolfGame *state){
    memset(state,0,sizeof *state);BIND_GAME(state);memset(&cpu,0,sizeof cpu);cpu.ix=cpu.iy=0xc000;
    for(uint16_t i=0;i<sizeof game_initial;i+=3){
        uint16_t offset=GET(game_initial+i)|((uint16_t)GET(game_initial+i+1)<<8);
        state->ram[offset]=GET(game_initial+i+2);
    }
    memset(state->ram+0x200,192,64);
    M(0xc1a0)=1;
    for(uint8_t i=0;i<10;i++)state->second_weapon[i]=M(weapon_at(i));
}
/* Stage entry snapshots contain ROM-derived palettes, quotas and CHR source
 * addresses. Campaign transitions preserve the live state and apply only the
 * resets performed by the original stage-entry path. */
static const uint8_t *stage_patch(uint8_t stage){
#ifdef __AVR__
    return (const uint8_t*)pgm_read_word(stage_patches+stage);
#else
    return stage_patches[stage];
#endif
}
void WolfGameInitStage(WolfGame *state,uint8_t stage){
    if(stage>=6)stage=0;
    WolfGameInit(state);
    const uint8_t *p=stage_patch(stage);
    for(uint8_t n=GET(stage_patch_counts+stage);n;n--,p+=3){
        uint16_t at=GET(p)|((uint16_t)GET(p+1)<<8);state->ram[at]=GET(p+2);
    }
}
static void stage_entry(WolfGame *state,uint8_t stage){
    /* 0C33 CHR source registers, then 0419 palette and 0465 quotas. */
    M(0xc053)=4;M(0xc054)=5;putw(0xc1fc,0x4000+(uint16_t)stage*0x1800);
    if(stage==5||stage>=6){M(0xc053)=6;M(0xc054)=7;putw(0xc1fc,stage>=6?0x5800:0x4000);}
    for(uint8_t i=0;i<3;i++)M(0xc170+i*2)=GET(&stage_info[stage][i]);
    for(uint8_t i=0;i<16;i++)M(0xc420+i)=GET(&stage_info[stage][i+3]);
    for(uint8_t i=0;i<16;i++)M(0xc430+i)=GET(stage_sprite_palette+i);
    M(0xc006)=M(0xc008)=M(0xc040)=M(0xc400)=M(0xc080)=M(0xc147)=M(0xc1a1)=0;
    M(0xc1f0)=M(0xc1f1)=M(0xc1f4)=M(0xc1fe)=M(0xc1f5)=M(0xc1f6)=0;
    memset(&M(0xc200),192,64);memset(&M(0xc280),0,128);M(0xc011)=0;
    state->first=state->previous_buttons=state->second_buttons=0;
    if(M(0xc102)==4)M(0xc14b)=M(0xc14f)=M(0xc14c)=0;
}
/* ROM $029a/$0e22: one random destination in missions 1..4 and one of
 * two quota sets. Online callers supply a confirmed frame as the seed. */
void WolfGamePlan(WolfGame *state,uint16_t seed){
    BIND_GAME(state);seed+=(uint16_t)((seed>>8)|(seed<<8));
    putw(0xc051,seed);M(0xc050)=seed;
    M(0xc058)=(seed&3)+1;M(0xc059)=(seed>>2)&1;M(0xc05b)=0;
}
uint8_t WolfGameAmbush(WolfGame *state){
    BIND_GAME(state);uint8_t stage=M(0xc102);
    if(M(0xc05b)||stage<1||stage>4||M(0xc058)!=stage)return 0;
    M(0xc05a)=1;stage_entry(state,6+(M(0xc059)&1));return 1;
}
uint8_t WolfGameContinue(WolfGame *state){
    BIND_GAME(state);
    uint8_t stage=M(0xc102);
    if(M(0xc040)!=1||!M(0xc1f4))return 0;
    if(M(0xc05a)){
        M(0xc05a)=M(0xc108)=0;M(0xc05b)=1;stage_entry(state,stage);return 2;
    }
    if(stage>=5||(stage==4&&!M(0xc14c)))return 0;
    M(0xc300+stage)=1;
    if(stage==3){M(0xc118)=M(0xc119)=9;if(state->coop)state->second_weapon[1]=state->second_weapon[2]=9;}
    uint8_t recovery=stage==2?20:3;
    M(0xc105)=M(0xc105)<recovery?0:M(0xc105)-recovery;
    if(state->coop)for(uint8_t p=0;p<2;p++)state->damage[p]=state->damage[p]<recovery?0:state->damage[p]-recovery;
    M(0xc108)=0;
    if(stage==4){M(0xc14d)=M(0xc14c);M(0xc14e)=M(0xc14b)=0;}
    stage++;M(0xc102)=stage;
    stage_entry(state,stage);
    return 1;
}
/* SMS $083f/$02f7: retain campaign statistics, flags and difficulty. A retry
 * is allowed once in missions 0..3, replenished by the next mission clear.
 * Co-op applies the same starting resources independently to each player. */
void WolfGameRetry(WolfGame *state){
    BIND_GAME(state);
    static const uint16_t reset[] FLASH={0x05a,0x060,0x061,0x066,0x078,0x0e0,
        0x103,0x104,0x105,0x11a,0x11b,0x190,0x191,0x192,0x1a8,0x1a9,0x1aa,0x1ab};
    for(uint8_t i=0;i<sizeof reset/sizeof *reset;i++){
#ifdef __AVR__
        state->ram[pgm_read_word(reset+i)]=0;
#else
        state->ram[reset[i]]=0;
#endif
    }
    M(0xc006)=0;M(0xc066)=1;
    M(0xc108)=1;M(0xc116)=0x20;M(0xc118)=M(0xc119)=5;
    state->damage[0]=state->damage[1]=0;
    state->second_weapon[0]=0x20;state->second_weapon[1]=state->second_weapon[2]=5;
    memset(state->second_weapon+6,0,4);memset(state->second_grenade,0,7);
    stage_entry(state,M(0xc102));
}
#ifndef WOLF_ASM
void __attribute__((noinline)) WolfGameTick(WolfGame *state,const WolfInput *input){
    BIND_GAME(state);cpu.sp=0;secondary_sprites=0;interval_render=1;
    if(M(0xc040)&&M(0xc1f4))return;
    if(M(0xc1f1))n_0b76();
    camera();graphics_transition();M(0xc011)=0;
    memset(state->ram+0x20a,224,42);
    M(0xc006)=(input->buttons&OW_FIRE)?32:0;
    M(0xc089)=(input->buttons&~state->previous_buttons&OW_GRENADE)?4:0;
    state->previous_buttons=input->buttons;
    M(0xc1a3)=input->x;M(0xc1a2)=input->y;
    n_11fc();n_55d2();n_56fe();n_52f8();n_2cd0();n_15c0();n_08aa();
    M(0xc10b)=0;
    state->ticks++;
}
void __attribute__((noinline)) WolfGameTickPair(WolfGame *state,const WolfInput pair[2],uint8_t players){
    BIND_GAME(state);
    if(players==3&&!state->coop){state->damage[0]=M(0xc105);state->coop=1;}
    state->weapon_owner=0;
    WolfInput primary=pair[players==2];
    if(state->coop&&state->damage[0]>=27)primary.buttons=0;
    WolfGameTick(state,&primary);
    if(players!=3||M(0xc040))return;
    /* Run player two's weapon and ray only. Spawn, movement, projectiles,
     * supplies and the camera have already taken their one source tick. */
    swap_weapon();
    uint8_t saved[4]={M(0xc110),M(0xc111),M(0xc112),M(0xc1b4)};
    state->weapon_owner=1;
    swap_grenade();secondary_sprites=1;
    uint8_t buttons=state->damage[1]>=27?0:pair[1].buttons;
    M(0xc110)=M(0xc1b4)=0;
    M(0xc006)=(buttons&OW_FIRE)?32:0;
    M(0xc089)=(buttons&~state->second_buttons&OW_GRENADE)?4:0;
    state->second_buttons=buttons;
    M(0xc1a3)=pair[1].x;M(0xc1a2)=pair[1].y;n_11fc();n_55d2();
    if(M(0xc110)){
        if(M(0xc0e0)==1)n_591d();
        /* Supply collision without advancing its movement/animation. */
        for(uint8_t i=0;i<2&&M(0xc110);i++){
            cpu.ix=i?0xc1d0:0xc1c6;
            if(M(cpu.ix)==2){M(0xc146)=i;n_5420();}
        }
    }
    if(M(0xc110)||M(0xc127))n_177b();
    swap_grenade();secondary_sprites=0;
    M(0xc110)=saved[0];M(0xc111)=saved[1];M(0xc112)=saved[2];M(0xc1b4)=saved[3];
    swap_weapon();
    M(0xc10b)=0;
}
#endif

/* Interval engine. The expensive source instruction graph remains the enemy
 * event kernel; weapons and grenade clocks use native state operations. Events
 * in either half retain their own input/position and precede the corresponding
 * enemy step. This is deliberately not a doubled-velocity approximation. */
static void fired_count(void){
    for(int8_t offset=0x02;offset>=0;offset--){
        uint8_t value=M(0xc180+offset)+1;
        if((value&15)>9)value+=6;
        M(0xc180+offset)=value>=0xa0?0:value;
        if(value<0xa0)break;
    }
}
#ifdef __AVR__
extern void WolfSceneryShot(uint8_t radius);
#endif
static void weapon_event(void){
    if(!M(0xc1a1)){
        M(0xc1a1)=1;M(0xc1a2)=M(0xc1a4)=72;M(0xc1a3)=M(0xc1a5)=120;
        M(0xc1a7)=M(0xc1a6);M(0xc1b1)=0;return;
    }
    /* Absolute device coordinates have already advanced at 60 Hz. Preserve
     * the source's neutral internal acceleration bookkeeping for comparison. */
    if(++M(0xc1b1)>M(0xc1ac)){
        M(0xc1b1)=0;uint8_t v=M(0xc1a7)-16;
        M(0xc1a7)=v<M(0xc1a6)?M(0xc1a6):v;
    }
    M(0xc111)=M(0xc1a2);M(0xc112)=M(0xc1a3);
    if(M(0xc1b3)){
        if(++M(0xc1b2)>=60){
            M(0xc1b2)=0;
            if(M(0xc116)<5){M(0xc116)++;M(0xc129)=1;}
            goto powerup_clock;
        }
    }
    if(M(0xc1b0))M(0xc1b0)--;
    if(M(0xc040))goto powerup_clock;
    if((M(0xc006)&32)&&!M(0xc1b0)){
        uint8_t fire=1;
        if(!M(0xc1a8)){
            uint8_t ammo=M(0xc116);
            if(ammo)M(0xc116)=ammo-((ammo&15)?1:7);
            else if(M(0xc118)){M(0xc118)--;M(0xc116)=0x20;}
            else{M(0xc1b3)=1;fire=0;}
        }
        if(fire){
#ifdef __AVR__
            WolfSceneryShot(0);
#endif
            M(0xc129)=1;M(0xc10a)=M(0xc10b)=16;M(0xc110)=1;
            fired_count();M(0xc1b0)=M(0xc1a8)?10:11;
        }
        else goto powerup_clock;
    }
    if((M(0xc089)&4)&&M(0xc119)){
        M(0xc119)--;M(0xc129)=M(0xc110)=M(0xc1b4)=M(0xc11a)=1;
        M(0xc11b)=0;M(0xc10a)=M(0xc10b)=17;
#ifdef __AVR__
        WolfSceneryShot(12);
#endif
    }
powerup_clock:
    if(M(0xc1a8)&&++M(0xc1a9)>=50){
        M(0xc1a9)=0;M(0xc1ab)=1;
        if(--M(0xc1aa)==255)M(0xc1a8)=0;
    }
}
static void grenade_sprite(uint8_t count,uint8_t pose,uint16_t table){
    cpu.a=52;cpu.b=count;cpu.c=pose;cpu.d=M(0xc11c);cpu.e=M(0xc11d);
    cpu.h=table>>8;cpu.l=table;M(0xc12e)=0;n_0ea0();
}
static void grenade_clear(void){cpu.b=12;cpu.c=52;n_0f0b();}
static void grenade_event(void){
    if(!M(0xc11a))return;
    switch(M(0xc11b)){
    case 0:M(0xc11b)=1;break;
    case 1:M(0xc11c)=M(0xc111);M(0xc11d)=M(0xc112);M(0xc11b)=2;break;
    case 2:
        if(++M(0xc11e)<16)grenade_sprite(8,0,0x56e4);
        else{
            if(!M(0xc0e8))M(0xc127)=1;
            M(0xc11e)=0;M(0xc11b)=3;M(0xc143)=M(0xc11c);M(0xc144)=M(0xc11d);
            grenade_clear();
        }
        break;
    case 3:
        M(0xc12e)=0;
        if(++M(0xc11e)<32)grenade_sprite(6,M(0xc11e)&3,0x5694);
        else{grenade_clear();M(0xc11b)=M(0xc11a)=M(0xc11e)=M(0xc0e8)=0;}
        break;
    }
}
static void interval_event(const WolfInput pair[2],uint8_t players){
    cpu.sp=0;secondary_sprites=0;game->weapon_owner=0;
    if(M(0xc040)&&M(0xc1f4))return;
    if(M(0xc1f1))n_0b76();
    camera();graphics_transition();M(0xc011)=0;memset(&M(0xc20a),224,42);
    const WolfInput *input=pair+(players==2);
    uint8_t buttons=game->coop&&game->damage[0]>=27?0:input->buttons;
    M(0xc006)=(buttons&OW_FIRE)?32:0;
    M(0xc089)=(buttons&~game->previous_buttons&OW_GRENADE)?4:0;
    game->previous_buttons=buttons;
    M(0xc1a3)=input->x;M(0xc1a2)=input->y;
    weapon_event();grenade_event();
    n_56fe();n_52f8();n_2cd0();n_15c0();n_08aa();
#ifdef __AVR__
    extern void WolfAudioRequest(uint8_t cue);
    extern void WolfAudioCommit(void);
    if(M(0xc10b))WolfAudioRequest(M(0xc10a));
#endif
    M(0xc10b)=0;game->ticks++;
    if(players!=3||M(0xc040)){
#ifdef __AVR__
        WolfAudioCommit();
#endif
        return;
    }
    swap_weapon();swap_grenade();secondary_sprites=1;game->weapon_owner=1;
    uint8_t saved[4]={M(0xc110),M(0xc111),M(0xc112),M(0xc1b4)};
    buttons=game->damage[1]>=27?0:pair[1].buttons;
    M(0xc110)=M(0xc1b4)=0;M(0xc006)=(buttons&OW_FIRE)?32:0;
    M(0xc089)=(buttons&~game->second_buttons&OW_GRENADE)?4:0;game->second_buttons=buttons;
    M(0xc1a3)=pair[1].x;M(0xc1a2)=pair[1].y;weapon_event();grenade_event();
    if(M(0xc110)){
        if(M(0xc0e0)==1)n_591d();
        for(uint8_t i=0;i<2&&M(0xc110);i++){
            cpu.ix=i?0xc1d0:0xc1c6;
            if(M(cpu.ix)==2){M(0xc146)=i;n_5420();}
        }
    }
    if(M(0xc110)||M(0xc127))n_177b();
    swap_grenade();secondary_sprites=0;
    M(0xc110)=saved[0];M(0xc111)=saved[1];M(0xc112)=saved[2];M(0xc1b4)=saved[3];
    swap_weapon();
#ifdef __AVR__
    if(M(0xc10b))WolfAudioRequest(M(0xc10a));
    WolfAudioCommit();
#endif
    M(0xc10b)=0;
}
static __attribute__((noinline)) void advance_world_30(const WolfInput pair[2],uint8_t players,uint8_t first_players){
    if(first_players==3&&!game->coop)WolfGameJoin(game,game->last_players==2?2:1);
    /* A terminal fade can stop in this half, leaving no second emission. */
    interval_render=(M(0xc1f1)||M(0xc040));interval_event(game->pending,first_players);
    game->last_players=first_players;
    /* A join between samples takes effect at its original event boundary. */
    if(players==3&&!game->coop)WolfGameJoin(game,first_players);
    interval_render=1;interval_event(pair,players);game->last_players=players;game->updates++;
}
uint8_t __attribute__((noinline)) WolfGameSample(WolfGame *state,const WolfInput pair[2],uint8_t players){
    BIND_GAME(state);
    if(!state->first){memcpy(state->pending,pair,sizeof state->pending);state->first=1|(players<<1);return 0;}
    uint8_t first_players=state->first>>1;
    state->first=0;advance_world_30(pair,players,first_players);return 1;
}
