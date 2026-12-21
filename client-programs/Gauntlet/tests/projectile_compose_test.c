#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;typedef int16_t s16;
extern void ComposeProjectile(s16,s16);
extern void ProjectileSlots(u8,s16,u8 *);
extern u8 ProjectileRowMask(const u8 *,u8);
u8 cached_x,cached_y,sprite_count,s240_lut[1],s240_pair_lut[257],s240_cache[2048];
static u8 rows[25][32],trace[128],expected_trace[128],length;
#define ROW(n) rows[n]
const u8 *const s240_map_rows[] PROGMEM={
 ROW(0),ROW(1),ROW(2),ROW(3),ROW(4),ROW(5),ROW(6),ROW(7),
 ROW(8),ROW(9),ROW(10),ROW(11),ROW(12),ROW(13),ROW(14),ROW(15),
 ROW(16),ROW(17),ROW(18),ROW(19),ROW(20),ROW(21),ROW(22),ROW(23),ROW(24)};
volatile u8 passed;volatile u16 failure;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
static void record(u8 value){CHECK(length<128);trace[length++]=value;}
u8 SpriteBackground(u8 x,u8 y,u8 palette){
    CHECK(sprite_count<26);
    record(0);record(x);record(y);record(palette);record(sprite_count);
    rows[y-cached_y][(x-cached_x)&63]=96+sprite_count*4;
    s240_pair_lut[155]=1;
    return sprite_count++;
}
void ComposeHeroRow(const u8 *source,const u8 *line,u8 *row,u8 fx,u8 flash,u8 pairs){
    u16 offset=row-s240_cache;
    CHECK(flash==0 && pairs==4 && offset<2048);
    record(1);record(source-s240_pair_lut);record(offset);record(offset>>8);
    record(fx);record(line[0]);record(line[1]);record(line[2]);
}
#include "reference/projectile_compose.c"
static void setup(u8 pattern,u8 capacity,u8 seed){
    length=0;sprite_count=capacity;
    for(u8 y=0;y<25;++y)for(u8 x=0;x<32;++x){
        u8 v=x+y+seed;
        rows[y][x]=(v&3)?((u16)s240_lut>>8)+(v&3):96+(v%24)*4;
    }
    memset(s240_pair_lut,0xa5,257);
    for(u8 i=0;i<32;++i)s240_pair_lut[i]=pattern==0?0:pattern==1?0xff:pattern==2?(i<20?0:0xf0):(i&1?0x01:0x10);
}
int main(void){
    const u8 origins[8][2]={{0,0},{31,0},{63,0},{0,10},{31,35},{63,58},{0,59},{63,60}};
    const int8_t columns[5]={-1,0,29,30,31};
    const u8 capacities[4]={0,24,25,26};
    for(u8 c=0;c<8;++c){
        cached_x=origins[c][0];cached_y=origins[c][1];
        for(u8 a=0;a<5;++a)for(u8 fine=0;fine<64;++fine)for(u8 p=0;p<4;++p)for(u8 cap=0;cap<4;++cap){
            s16 px=(cached_x+columns[a])*8+(fine&7);
            s16 py=(cached_y+(a==0?-1:a==4?24:1))*8+(fine>>3);
            u8 saved_slots[6],saved_count,saved_length,saved_cache;
            setup(p,capacities[cap],c);
            ComposeProjectileReference(px,py);
            saved_count=sprite_count;saved_length=length;saved_cache=s240_pair_lut[155];
            memcpy(expected_trace,trace,length);memcpy(saved_slots,s240_pair_lut+144,6);
            setup(p,capacities[cap],c);
            ComposeProjectile(px,py);
            CHECK(length==saved_length && !memcmp(trace,expected_trace,length));
            CHECK(sprite_count==saved_count && s240_pair_lut[155]==saved_cache);
            CHECK(!memcmp(saved_slots,s240_pair_lut+144,6));
            CHECK(s240_pair_lut[143]==0xa5 && s240_pair_lut[150]==0xa5);
        }
    }
    passed=1;test_done();for(;;);
}
