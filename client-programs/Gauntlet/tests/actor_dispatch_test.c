/* Ordered dispatch and potion rules, with mutable player contexts. */
#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;typedef uint32_t u32;
typedef struct {u8 x,y,kind,direction,hp,flags;u16 due;} Monster;
#include "characters.h"
asm(".global hero_potion_power");
u8 bomb_class;
volatile u8 player_count,monster_work,player_enabled,player_effects[4];
volatile u16 player_health,player_px,player_py,player_kills;
struct {u16 px,py,health,unused[4];u8 rest[19],effects[4];} other;
static Monster source;
static u8 trace[128],expected_trace[128],length,seed,side;
volatile u8 passed;
volatile u16 failure,cases;
extern void NativeActor(u8,u8),BombActor(u8,Monster *);
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static void byte(u8 v){CHECK(length<sizeof trace);trace[length++]=v;}
static void word(u16 v){byte(v);byte(v>>8);}
static void record(const Monster *m){for(u8 i=0;i<8;++i)byte(((const u8 *)m)[i]);}
void Get(u8 slot,Monster *m){byte(1);byte(slot);*m=source;record(m);}
void Put(u8 slot,Monster *m){byte(2);byte(slot);record(m);m->direction^=seed;}
void Remove(u8 slot,Monster *m){byte(3);byte(slot);record(m);m->kind=0;player_kills^=seed;}
void QueueDraw(void){byte(4);}
void LevelRestore(u8 x,u8 y){byte(5);byte(x);byte(y);}
void LevelObject(u8 x,u8 y,u8 kind){byte(6);byte(x);byte(y);byte(kind);}
void Generate(u8 slot,Monster *m){byte(7);byte(slot);record(m);m->due=seed*9;}
void Move(u8 slot,Monster *m){byte(8);byte(slot);record(m);byte(side);word(player_px);word(player_py);word(player_health);--player_health;++player_px;m->flags^=seed;}
void PlayerSwap(void){byte(9);byte(side);u16 n=player_px;player_px=other.px;other.px=n;n=player_py;player_py=other.py;other.py=n;n=player_health;player_health=other.health;other.health=n;side^=1;}
void DragonReset(u8 slot){byte(10);byte(slot);}
static void BombActorReference(u8 slot,Monster *m){
    if(m->kind==27){DragonReset(slot);return;}
    if(m->kind==26){
        /* NES $bca8: unupgraded warrior resets it; the middle powers
         * transform it into a sorcerer; the strongest potions kill it. */
        if(bomb_class>=5){Remove(slot,m);++player_kills;return;}
        m->kind=bomb_class?22:26;m->hp=bomb_class?3:1;m->flags=0;
        Put(slot,m);LevelRestore(m->x,m->y);QueueDraw();return;
    }
    if(m->kind==24||m->kind==25){Remove(slot,m);++player_kills;return;}
    u8 group=m->kind==18?0:(m->kind>=19&&m->kind<=23)?1:
             m->kind>=28&&m->kind<=30?2:(m->kind>=31&&m->kind<=45)?3:255;
    if(group==255)return;
    u8 power=pgm_read_byte(&hero_potion_power[bomb_class][group]);
    if((m->hp&127)<=power){Remove(slot,m);++player_kills;}
    else {
        m->hp-=power;
        if(group>=2)m->kind-=power;
        /* NES $9a78/$9a96 redraws even an unaffected generator. That work
         * consumes queue capacity and determines where the sweep pauses. */
        Put(slot,m);LevelObject(m->x,m->y,m->kind);QueueDraw();
    }
}
void PlayerActorSwap(void){PlayerSwap();}
static u16 __attribute__((noinline)) Distance(u16 ax,u16 ay,u16 x,u16 y){
    /* World coordinates are 0..511, so signed differences cannot overflow. */
    s16 dx=ax-x,dy=ay-y;
    return (dx<0?-dx:dx)+(dy<0?-dy:dy);
}
static void NativeActorReference(u8 entry,u8 slot){
    Monster m;Get(slot,&m);if(!m.kind)return;
    ++monster_work;
    if(entry==2)BombActorReference(slot,&m);
    else if(entry==1)Generate(slot,&m);
    else {
        u16 ax=m.x*8,ay=m.y*8;
#define DIST(x,y) Distance(ax,ay,x,y)
        u8 second=player_count==2&&other.health&&!(other.effects[0]&1)&&
            (!player_health||(player_effects[0]&1)||DIST(other.px,other.py)<DIST(player_px,player_py));
#undef DIST
#if !GAUNTLET_TAS_COMPAT
        if(!second&&player_enabled&&!player_health)return;
#endif
        if(second)PlayerSwap();Move(slot,&m);if(second)PlayerSwap();
    }
}

static void Init(u8 slot,u8 s){
 static const u16 coordinates[16]={0,1,7,8,9,255,256,511,512,1023,32767,32768,32769,65527,65534,65535};
 seed=s;side=0;length=0;
 source=(Monster){slot*13+s,slot*29+s*71,slot*17+s,slot^s,slot+s*7,s*19,(u16)(slot*257)};
 player_px=coordinates[s&15]+slot*7;player_py=coordinates[(s+5)&15]^(slot*19);
 other.px=coordinates[(s+9)&15]^(slot*37);other.py=coordinates[(s+12)&15]+slot*23;
 player_health=s==6?0:(u16)(65535-slot);other.health=s==7?0:(u16)(slot+1);
 player_count=s<3?s:2;
 if(s==3){other.px=player_px;other.py=player_py;}
 if(s==4){other.px=source.x*8;other.py=source.y*8;}
 if(s==5){player_px=source.x*8;player_py=source.y*8;}
 if(s==8)player_count=255;
 bomb_class=s&7;monster_work=255;player_kills=65535;
 player_enabled=1;memset((void *)player_effects,0,4);memset(other.effects,0,4);
 /* Solo death, both dead, either sole survivor, ignored second-player
  * context, transient excluded targets, and the free-camera benchmark. */
 if(s>=16){
  player_count=s==16?1:2;
  player_health=(s==16||s==17||s==19||s==20||s==21)?0:100;
  other.health=(s==17||s==18||s==21)?0:100;
  if(s==20||s==22)other.effects[0]=1;
  if(s==21)player_enabled=0;
  if(s==23)player_effects[0]=1;
 }
}
static void NativeCheck(u8 slot,u8 s,u8 entry){
 Init(slot,s);NativeActorReference(entry,slot);
 u8 n=length,work=monster_work,selected=side;u16 kills=player_kills;
 u16 values[6]={player_px,player_py,player_health,other.px,other.py,other.health};memcpy(expected_trace,trace,n);
 Init(slot,s);NativeActor(entry,slot);
 CHECK(n==length&&!memcmp(trace,expected_trace,n));CHECK(work==monster_work&&selected==side&&kills==player_kills);
 CHECK(values[0]==player_px&&values[1]==player_py&&values[2]==player_health&&values[3]==other.px&&values[4]==other.py&&values[5]==other.health);++cases;
}
int main(void){
 static const u8 hp[16]={0,1,2,3,4,5,6,63,126,127,128,129,130,131,254,255};
 for(u16 kind=0;kind<256;++kind)for(u8 hero=0;hero<8;++hero)for(u8 i=0;i<16;++i){
  Monster a={kind*13,i*17,kind,i,hp[i],kind+i,(u16)(kind*257)},b=a;
  seed=i;bomb_class=hero;length=0;player_kills=65535;BombActorReference(kind,&a);
  u8 n=length;u16 kills=player_kills;memcpy(expected_trace,trace,n);
  length=0;player_kills=65535;BombActor(kind,&b);
  CHECK(n==length&&!memcmp(trace,expected_trace,n));CHECK(kills==player_kills&&!memcmp(&a,&b,8));++cases;
 }
 for(u16 slot=0;slot<256;++slot)for(u8 s=0;s<24;++s)for(u8 entry=0;entry<4;++entry)NativeCheck(slot,s,entry);
 CHECK(cases==57344);passed=1;test_done();for(;;){}
}
