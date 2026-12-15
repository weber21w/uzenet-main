/* Actual game supplies the canonical C search, terrain and animation data. */
#define JNB_HOST_TEST 1
#define JNB_ASM_GAME 0
#define JnbBanAtCell ReferenceCell
#define JnbBanAtPixel ReferencePixel
#define JnbPlayerImage ReferenceImage
#include "../JumpnBump.c"
#undef JnbBanAtCell
#undef JnbBanAtPixel
#undef JnbPlayerImage
#include <string.h>
extern u8 JnbBanAtCell(u8,u8);
static u8 BaselineRandom(void){return JnbRandomNext(&lfsr_seed);}
#define rand8 BaselineRandom
#define choose_spawn BaselineSpawn
#include "../gameplay/jnb_spawn_ref.inc"
#undef choose_spawn
#undef rand8
extern u16 JnbMeasureCoreCall(void (*)(void),u16,u16,u16);
extern u8 JnbCheckCoreAbi(void (*)(void),u16,u16);
volatile u8 core_result;
volatile uint32_t core_cases,core_clocks[54];
static player_t original[4],expected[4];
static void setup(u16 value){
    for(u8 k=0;k<sizeof player;k++)((u8*)player)[k]=(u8)(value+k*37u);
    for(u8 k=0;k<4;k++){
        player[k].x=(u16)(value*109u+k*2053u);
        player[k].y=(u16)(value*73u+k*1543u);
    }
    player_enabled=value>>4;
}
static void check(u16 seed,u8 slot){
    memcpy(original,player,sizeof player);u8 enabled=player_enabled;
    lfsr_seed=seed;choose_spawn(slot);u16 final_seed=lfsr_seed;
    memcpy(expected,player,sizeof player);
    memcpy(player,original,sizeof player);lfsr_seed=seed;
    JnbChooseSpawn(slot,&lfsr_seed);
    if(lfsr_seed!=final_seed || memcmp(expected,player,sizeof player) || player_enabled!=enabled){core_result=1;for(;;);}
    core_cases++;
}
int main(void){
    TCCR1B=_BV(CS10);u16 value=0;
    do{setup(value);check(value,value&3);}while(++value);
    /* Seed zero repeats a blocked candidate for all 96 attempts. */
    for(u8 slot=0;slot<4;slot++){
        setup(slot);check(0,slot);
        if(player[slot].x!=(s16)((u16)(2+slot*4)<<10) || player[slot].y!=3072 || lfsr_seed!=0){core_result=2;for(;;);}
        core_cases++;
    }
    /* Fractional spacing boundaries, dead/enabled masks and every slot. */
    const s16 offsets[]={-2049,-2048,-2047,-1985,-1984,-1983,-65,-64,-63,-1,0,1,63,64,65,1983,1984,1985,2047,2048,2049};
    setup(0);player_enabled=0;lfsr_seed=0xace1u;choose_spawn(0);
    const s16 candidate_x=player[0].x,candidate_y=player[0].y;
    for(u8 i=0;i<21;i++)for(u8 j=0;j<21;j++)for(u8 slot=0;slot<4;slot++){
        setup(i*257u+j);player_enabled=15;
        for(u8 k=0;k<4;k++){player[k].x=candidate_x+offsets[i];player[k].y=candidate_y+offsets[j];player[k].state&=~STATE_DEAD;}
        player[slot].state|=STATE_DEAD;check(0xace1u,slot);
    }
    /* Fair C baseline already uses production assembly RNG and terrain. */
    for(u16 n=0;n<4096;n++){
        setup(n);memcpy(original,player,sizeof player);lfsr_seed=n+1;
        core_clocks[0]+=JnbMeasureCoreCall((void (*)(void))JnbChooseSpawn,n&3,(u16)&lfsr_seed,0);
        memcpy(expected,player,sizeof player);u16 final_seed=lfsr_seed;
        memcpy(player,original,sizeof player);lfsr_seed=n+1;
        core_clocks[1]+=JnbMeasureCoreCall((void (*)(void))BaselineSpawn,n&3,0,0);
        if(lfsr_seed!=final_seed || memcmp(expected,player,sizeof player)){core_result=3;for(;;);}
        core_cases++;
    }
    for(u8 slot=0;slot<4;slot++){
        setup(slot);lfsr_seed=0xace1u;
        if(!JnbCheckCoreAbi((void (*)(void))JnbChooseSpawn,slot,(u16)&lfsr_seed)){core_result=4;for(;;);}
        core_cases++;
    }
    core_result=165;for(;;);
}
