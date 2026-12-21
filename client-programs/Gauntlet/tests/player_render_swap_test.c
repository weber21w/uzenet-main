#include <stdint.h>
#include <string.h>
typedef uint8_t u8;
typedef uint16_t u16;
u16 player_px,player_py,player_health;
u8 player_pose,player_invulnerable,player_exit;
u8 other[33];
extern void PlayerRenderSwap(void);
volatile u8 passed;
volatile u16 failure;
volatile uint32_t cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
int main(void){
    const u8 offsets[9]={0,1,2,3,4,5,19,21,27};
    u8 *const fields[9]={(u8 *)&player_px,(u8 *)&player_px+1,
        (u8 *)&player_py,(u8 *)&player_py+1,(u8 *)&player_health,
        (u8 *)&player_health+1,&player_pose,&player_invulnerable,&player_exit};
    u8 before[33],original[9];
    for(uint32_t seed=0;seed<65536;++seed){
        for(u8 i=0;i<33;++i)other[i]=before[i]=(seed*29+(seed>>8)*13+i*37)^(seed>>(i&7));
        for(u8 i=0;i<9;++i)*fields[i]=original[i]=seed*17+(seed>>8)*7+i*53;
        PlayerRenderSwap();
        for(u8 i=0;i<9;++i){
            if(*fields[i]!=before[offsets[i]]){failure=1;goto done;}
            before[offsets[i]]=original[i];
        }
        if(memcmp(other,before,33)){failure=2;goto done;}
        PlayerRenderSwap();
        for(u8 i=0;i<9;++i)if(*fields[i]!=original[i]){failure=3;goto done;}
        for(u8 i=0;i<33;++i)
            if(other[i]!=(u8)((seed*29+(seed>>8)*13+i*37)^(seed>>(i&7)))){failure=4;goto done;}
        ++cases;
    }
    passed=1;
done:
    test_done();for(;;){}
}
