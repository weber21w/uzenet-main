#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
u8 monster_animation_phase,sprite_count,sprite_cells[39];
extern void LevelMonster(u8 x,u8 y,u8 kind,u8 direction);
extern void PlayerSpritesRestore(void);
volatile u8 passed;volatile u16 failure;volatile u32 cases;
static u8 trace[32],expected_trace[32],length,palette_seed,change_phase;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static void byte(u8 v){CHECK(length<sizeof trace);trace[length++]=v;}
void MonsterArt(u8 kind,u8 direction,u8 *art){
    byte(1);byte(kind);byte(direction);
    for(u8 i=0;i<5;++i){art[i]=i==4?palette_seed:kind*173U+direction*31U+i;byte(art[i]);}
    if(change_phase)monster_animation_phase^=132;
}
void Stamp(u8 x,u8 y,const u8 *refs,const u8 *pal,u8 mask){
    byte(2);byte(x);byte(y);byte(mask);
    for(u8 i=0;i<4;++i)byte(refs[i]);for(u8 i=0;i<4;++i)byte(pal[i]);
}
void RestoreSpriteCells(const u8 *cells,u8 count){
    CHECK(cells==sprite_cells);byte(3);byte(count);byte(sprite_count);
    /* Both wrappers must clear the count after the helper returns. */
    sprite_count=17;
}
#include "reference/monster_draw.c"
static void check(u8 x,u8 y,u8 kind,u8 direction,u8 phase){
    monster_animation_phase=phase;length=0;LevelMonsterReference(x,y,kind,direction);
    u8 n=length,p=monster_animation_phase;memcpy(expected_trace,trace,n);
    monster_animation_phase=phase;length=0;LevelMonster(x,y,kind,direction);
    CHECK(n==length&&!memcmp(trace,expected_trace,n)&&monster_animation_phase==p);++cases;
}
int main(void){
    for(u16 kind=0;kind<256;++kind)for(u16 direction=0;direction<256;++direction){
        palette_seed=kind+direction;change_phase=kind&1;check(63,58,kind,direction,kind^direction);
    }
    for(u16 palette=0;palette<256;++palette)for(u16 phase=0;phase<256;++phase){
        palette_seed=palette;change_phase=palette&1;check(0,0,19,phase&7,phase);
    }
    for(u16 x=0;x<256;++x)for(u16 y=0;y<256;++y){
        palette_seed=x+y;change_phase=0;check(x,y,x+y*31U,x-y,(x^y)&4);
    }
    for(u16 count=0;count<256;++count){
        sprite_count=count;length=0;PlayerSpritesRestoreReference();
        u8 n=length,result=sprite_count;memcpy(expected_trace,trace,n);
        sprite_count=count;length=0;PlayerSpritesRestore();
        CHECK(n==length&&!memcmp(trace,expected_trace,n)&&sprite_count==result);++cases;
    }
    CHECK(cases==196864UL);passed=1;test_done();for(;;){}
}
