/* Same C generator/constructor rules, with ordered helper effects. */
#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;typedef uint32_t u32;
typedef struct {u8 x,y,kind,direction,hp,flags;u16 due;} Monster;
static const s8 dx[8] PROGMEM={0,1,1,1,0,-1,-1,-1};
static const s8 dy[8] PROGMEM={1,1,0,-1,-1,-1,0,1};
asm(".global dx,dy");
u8 s240_cache[600];
volatile u8 monster_animation_phase,monster_active,monster_peak;
volatile u16 game_frame,monster_spawns;
volatile u8 passed;
volatile u16 failure;
volatile u32 cases,successes,terrain_probes,occupied_probes;
static u8 heads[32],links[128],ys[128],trace[384],expected[384],seed;
static u16 length;
extern void Generate(u8,Monster *);
extern u8 NesReadSlow(u16),GeneratorFamily(u8),GameBit(u8);
#define NesRead(a) NesReadSlow(a)
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static void byte(u8 v){CHECK(length<sizeof trace);trace[length++]=v;}
static void word(u16 v){byte(v);byte(v>>8);}
u8 ReadModel(u16 a){
 u8 v=0;
 if(a>=0x100&&a<0x120)v=heads[a-0x100];
 else if(a>=0x380&&a<0x400)v=links[a-0x380];
 else if(a>=0x500&&a<0x580)v=ys[a-0x500];
 else CHECK(0);
 byte(1);word(a);byte(v);return v;
}
u8 TerrainAt(u8 x,u8 y){byte(2);byte(x);byte(y);u8 v=(x*3+y*13+seed)%7<2;byte(v);++terrain_probes;return v;}
void Put(u8 slot,Monster *m){byte(3);byte(slot);for(u8 i=0;i<8;++i)byte(((u8 *)m)[i]);}
void ObjectInsert(u8 slot,u8 x){byte(4);byte(slot);byte(x);}
void QueueDraw(void){byte(5);byte(s240_cache[534]);s240_cache[534]=(s240_cache[534]+1)&15;}
void Occupy(u8 x,u8 y,u8 value){byte(6);byte(x);byte(y);byte(value);}
void LevelMonster(u8 x,u8 y,u8 kind,u8 frame){byte(7);byte(x);byte(y);byte(kind);byte(frame);}
static u8 FreeSlot(void){
    u8 slot=s240_cache[525];
    if(slot>=128)return 255;
    u8 next=NesRead(0x380+slot);
    /* NES generation retains the final free record. */
    if(next>=128)return 255;
    s240_cache[525]=next;return slot;
}
static u8 Spawn(u8 x,u8 y,u8 kind,u8 hp){
    x&=63;
    if(y>=128)y+=60;else if(y>=60)y-=60;
    /* NES $a8e1 probes one terrain cell and its object column. A full
     * 16px occupancy box incorrectly rejects adjacent half-tile actors. */
    if(TerrainAt(x,y))return 0;
    for(u8 object=NesRead(0x100+(x>>1));object<128;object=NesRead(0x380+object))
        if((u8)(NesRead(0x500+object)-y*4+4)<12)return 0;
    u8 slot=FreeSlot();if(slot==255)return 0;
    Monster m={x,y,kind,0,hp,1|monster_animation_phase,16};
    Put(slot,&m);ObjectInsert(slot,x);QueueDraw();Occupy(x,y,slot+1);LevelMonster(x,y,kind,0);
    ++monster_active;++monster_spawns;
    if(monster_active>monster_peak)monster_peak=monster_active;
    return 1;
}
static void GenerateReference(u8 slot,Monster *m){
    /* NES generator directions use 16-pixel offsets; normal movement uses 8.
     * The frame byte masks the free directions before highest-bit selection. */
    /* Spawn builds a separate actor; this generator's family stays fixed
     * throughout the direction probes and subsequent cooldown calculation. */
    u8 allowed=game_frame,family=GeneratorFamily(m->kind);
    for(s8 d=7;d>=0;--d)if(allowed&(GameBit(d))){
        s16 x=m->x+2*(s8)pgm_read_byte(dx+d),y=m->y+2*(s8)pgm_read_byte(dy+d);
        if(Spawn(x,y,0x12+family,m->hp)){
            u8 flags;flags=s240_cache[567];
            /* NES $9b10/$9b16/$9b1c: slow ghost/grunt/sorcerer generation flags. */
            m->due=(((m->kind<0x22||m->kind>=40)&&(flags&(GameBit(family))))?128:64);
            Put(slot,m);return;
        }
    }
    /* A failed NES generation leaves the zero cooldown eligible next tick. */
    m->due=0;Put(slot,m);
}

static void Init(u8 mask,u8 kind,u8 s,Monster *m){
 seed=s;
 static const u8 hp[8]={0,1,2,3,127,128,254,255};
 *m=(Monster){mask*13+s*71,mask*29+s*83,kind,mask,s<8?hp[s]:s,mask^s,(u16)(mask*257)};
 for(u8 c=0;c<32;++c)heads[c]=s&2?128:2;
 for(u8 i=0;i<128;++i){links[i]=128;ys[i]=i*37+mask*19+s*23;}
 if(s&4){links[2]=66;links[66]=127;}
 const u8 free_heads[8]={128,127,0,126,1,73,92,254};
 const u8 free_next[8]={0,128,1,127,254,94,127,0};
 s240_cache[525]=free_heads[s&7];if(free_heads[s&7]<128)links[free_heads[s&7]]=free_next[s&7];
 /* Avoid accidental cycles when the free record aliases a mock column. */
 if(s==2||s==3||s==5||s==6)for(u8 c=0;c<32;++c)heads[c]=128;
 s240_cache[534]=mask&15;s240_cache[567]=mask*73+s*17;
 monster_active=mask*29+s;monster_peak=mask*31+s;
 monster_spawns=65535-mask;monster_animation_phase=s&1?4:0;game_frame=(u16)(mask|s<<8);length=0;
}
static void Check(u8 mask,u8 kind,u8 s){
 Monster a,b;Init(mask,kind,s,&a);GenerateReference(mask,&a);
 u16 n=length;memcpy(expected,trace,n);
 u8 head=s240_cache[525],queue=s240_cache[534],active=monster_active,peak=monster_peak;u16 spawns=monster_spawns;
 if(spawns!=(u16)(65535-mask))++successes;
 Init(mask,kind,s,&b);Generate(mask,&b);
 CHECK(n==length&&!memcmp(trace,expected,n));CHECK(!memcmp(&a,&b,8));
 CHECK(head==s240_cache[525]&&queue==s240_cache[534]&&active==monster_active&&peak==monster_peak&&spawns==monster_spawns);++cases;
}
int main(void){
 for(u16 mask=0;mask<256;++mask)for(u8 kind=28;kind<=45;++kind)for(u8 s=0;s<8;++s)Check(mask,kind,s);
 /* Full kind-byte and coordinate patterns also exercise GameBit's out-of-range family. */
 for(u16 kind=0;kind<256;++kind)for(u8 s=0;s<8;++s)Check(kind^0xa5,kind,s);
 CHECK(cases==38912&&successes>1000);passed=1;test_done();for(;;){}
}
