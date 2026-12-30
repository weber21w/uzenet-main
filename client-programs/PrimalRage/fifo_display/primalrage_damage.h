/* Arcade $14644/$143ce/$145a6. Foreground simulation, rollback-covered.
 * Damage is accumulated in native percentage points; native life is 120.
 * Life maps cumulatively to the port's 144 units without per-hit drift. */
/* damage's high bit latches native combo-break protection. Values above
 * 127 have the same scaling tier, so saturation preserves every threshold. */
typedef struct {uint8_t repeats[14],damage,health;} PrimalCombo;
/* Fill the otherwise unused gap before the page-aligned scanout palette.
 * Explicit .data keeps these zero-initialized bytes out of post-palette BSS. */
static PrimalCombo primal_combo[2] __attribute__((section(".bss.primal_state")))={{0}};
/* $14644 applies repeat stun first, then CPU bonuses below the combo
 * threshold. Return percentage damage and native stun as the AVR word pair. */
#include "primalrage_damage_status_core.h"
static uint16_t primal_damage_status[2] __attribute__((section(".bss.primal_state")))={0,0};
static __attribute__((naked,noinline,section(".primal_status_filler"))) void PrimalDamageStatusBegin(uint8_t i){
    __asm__("lds r18,game_mode\n\ttst r18\n\tbreq 1f\n\t"
            "ldi r18,16\n\tmul r24,r18\n\tmovw r26,r0\n\tclr __zero_reg__\n\t"
            "subi r26,lo8(-(primal_combo+15))\n\tsbci r27,hi8(-(primal_combo+15))\n\tld r20,X\n\t"
            "mov r21,r20\n\tsubi r21,85\n\tcpi r21,35\n\tbrsh 1f\n\t"
            "ldi r26,lo8(primal_combo+31)\n\tldi r27,hi8(primal_combo+31)\n\tsub r26,r0\n\tsbc r27,__zero_reg__\n\tld r21,X\n\t"
            "sub r20,r21\n\tcpi r20,61\n\tbrlt 1f\n\t"
            "mov r30,r24\n\tadd r30,r30\n\tldi r31,0\n\tsubi r30,lo8(-(primal_damage_status))\n\tsbci r31,hi8(-(primal_damage_status))\n\t"
            "ld r22,Z\n\tldd r23,Z+1\n\tcp __zero_reg__,r22\n\tcpc __zero_reg__,r23\n\tbrlt 1f\n\t"
            "ldi r22,lo8(1200)\n\tldi r23,hi8(1200)\n\tst Z,r22\n\tstd Z+1,r23\n\t"
            "ldi r26,lo8(game+137)\n\tldi r27,hi8(game+137)\n\tadd r26,r24\n\tadc r27,__zero_reg__\n\tst X,__zero_reg__\n1: ret");
}
typedef char PrimalStatusStunOffset[(offsetof(Game,dizzy)==137&&sizeof(PrimalCombo)==16)?1:-1];
/* Both words stay in 0..1200. Borrow after subtracting one
 * identifies zero, leaving its stored value unchanged. Basic naked ASM
 * uses only caller-clobbered registers and preserves the zero register. */
static __attribute__((naked,noinline,section(".primal_status_filler"))) void PrimalDamageStatusTick(void){
    __asm__("ldi r30,lo8(primal_damage_status)\n\tldi r31,hi8(primal_damage_status)\n\t"
            "ld r24,Z\n\tldd r25,Z+1\n\tsbiw r24,1\n\tbrcs 1f\n\tst Z,r24\n\tstd Z+1,r25\n"
            "1: ldd r24,Z+2\n\tldd r25,Z+3\n\tsbiw r24,1\n\tbrcs 2f\n\tstd Z+2,r24\n\tstd Z+3,r25\n2: ret");
}
static __attribute__((noinline,noclone)) uint16_t PrimalImpact(uint8_t target,uint8_t damage,uint8_t stun){
    uint8_t total=GAME_SLOT(primal_combo,target).damage&127;
    uint8_t attacker=!!GAME_SLOT(primal_damage_status,target^1);
    if(total>=40&&!attacker){
        if(total>70)damage>>=3;
        else if(total>60)damage>>=2;
        else if(total>50)damage>>=1;
        else damage=(uint16_t)damage*3/4;
        stun=0;
    }else{
        if(game.combo_hits[target]>4)stun>>=2;else if(game.combo_hits[target]>2)stun>>=1;
        if(attacker){
            damage+=(uint16_t)damage*2/5;stun+=(uint16_t)stun*2/5;
        }else if(GAME_SLOT(primal_damage_status,target)){
            damage-=(uint16_t)damage*3/20;stun-=(uint16_t)stun*3/20;
        }
        if(!game_mode&&!target){
            uint16_t bonus=PrimalCpuData(PRIMAL_AI_MODIFIERS_DIRECTORY+primal_adaptive.level*2,2);
            damage+=(uint16_t)damage*(uint8_t)bonus/100;
            stun+=(uint16_t)stun*(bonus>>8)/100;
        }
        stun=(uint16_t)stun*68/100;
    }
    return damage|((uint16_t)stun<<8);
}
#define PrimalScale(target,damage) ((uint8_t)PrimalImpact((target),(damage),0))
/* Foreground-only packed repeat update. Internal attacker slots are0/1.
 * Native primary sets0..23 and32..44 own distinct three-bit counters.
 * Count7 saturates above every supplied limit. Bit111 is the once latch.
 * Only caller-clobbered registers/SREG are touched; r1 stays zero. No I/O,
 * stack-pointer writes, interrupt masks or video/audio services occur here. */
typedef char PrimalRepeatAsmLayout[(sizeof(PrimalCombo)==16&&offsetof(PrimalCombo,damage)==14&&offsetof(Game,combo_hits)==56)?1:-1];
static __attribute__((naked,noinline,noclone)) uint8_t PrimalRepeat(uint8_t attacker,uint8_t move,uint8_t limit){
    __asm__(
        "cpi r22,24\n\tbrlo 1f\n\tsubi r22,8\n\tcpi r22,24\n\tbrlo 8f\n\tcpi r22,37\n\tbrlo 1f\n"
        "8: ldi r24,0\n\tret\n"
        "1: ldi r18,1\n\teor r24,r18\n\tmov r21,r24\n\tswap r24\n\t"
        "ldi r26,lo8(primal_combo)\n\tldi r27,hi8(primal_combo)\n\tadd r26,r24\n\tadc r27,__zero_reg__\n\t"
        "ldi r30,lo8(game+56)\n\tldi r31,hi8(game+56)\n\tadd r30,r21\n\tadc r31,__zero_reg__\n\tld r21,Z\n\tmovw r30,r26\n\t"
        "sbrs r20,4\n\trjmp 2f\n\tldd r18,Z+13\n\tbst r18,7\n\tori r18,128\n\tstd Z+13,r18\n\tbrtc 2f\n\ttst r21\n\tbrne 7f\n"
        "2: andi r20,15\n\tmov r18,r22\n\tlsl r22\n\tadd r22,r18\n\tmov r23,r22\n\tlsr r23\n\tlsr r23\n\tlsr r23\n\t"
        "add r30,r23\n\tadc r31,__zero_reg__\n\tandi r22,7\n\tld r24,Z\n\tldd r25,Z+1\n\tmovw r18,r24\n\tldi r23,1\n\tmov r0,r22\n\trjmp 4f\n"
        "3: lsr r19\n\tror r18\n\tlsl r23\n"
        "4: dec r0\n\tbrpl 3b\n\tandi r18,7\n\tcpi r18,7\n\tbreq 6f\n\tadd r24,r23\n\tadc r25,__zero_reg__\n\tst Z,r24\n\tstd Z+1,r25\n"
        /* All supplied limits are0..5. Comparing the old count >=limit
         * equals comparing the incremented/saturated count >limit. */
        "6: tst r21\n\tbreq 9f\n\tcp r18,r20\n\tbrlo 9f\n"
        "7: adiw r26,14\n\tld r18,X\n\tori r18,128\n\tst X,r18\n"
        "rjmp 8b\n"
        "9: ldi r24,1\n\tret");
}

static void PrimalLife(uint8_t target,uint8_t damage,uint8_t blocked){
    PrimalCombo *c=&GAME_SLOT(primal_combo,target);
    if(!blocked){uint16_t sum=(c->damage&127)+damage;c->damage=(c->damage&128)|(sum>127?127:sum);}
    uint8_t life=120;
    if(damage<100){uint8_t sum=c->health+damage+damage/5;life=sum>120?120:sum;}
    c->health=life;
    GAME_SLOT(game.fighter,target).hp=144-c->health-c->health/5;
    if(!game_mode){
        int8_t gap=GAME_SLOT(primal_combo,0).health-GAME_SLOT(primal_combo,1).health;
        int8_t delta=primal_adaptive.level-primal_adaptive.saved;
        if(gap>=60&&!delta)PrimalAiChange(-1);
        else if(gap<=-40&&(!delta||(gap<=-80&&delta<=1)))PrimalAiChange(1);
    }
}

typedef char PrimalStatusActorOffsetsFit[(sizeof primal_combo<=256&&sizeof primal_damage_status<=256)?1:-1];
