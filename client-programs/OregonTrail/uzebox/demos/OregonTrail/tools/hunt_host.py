"""Compile production hunting helpers with a deterministic host SPI-RAM backend."""
from pathlib import Path
import ctypes as C,subprocess
ROOT=Path(__file__).resolve().parents[1]
def compile_hunt(directory):
 src=(ROOT/'hunting_game.c').read_text()
 def part(a,b):return src[src.index(a):src.index(b)]
 wrapper='''#include <stdint.h>
#include <string.h>
#include "hunt_field.h"
#include "hunt_random.h"
#include "hunt_projectile.h"
#include "hunt_hunter.h"
#include "hunting_game.h"
#include "data/generated/sd/runtime_cache.inc"
#include "data/generated/runtime/runtime_blob.inc"
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
#define WaitHsyncSafe(n) ((void)(n))
#define A2HGR_HEIGHT 192u
#define A2HGR_BYTES_PER_ROW 40u
#define HUNT_W 280
#define HUNT_H 192
#define HUNT_BG_BANK 0u
#define HUNT_BG_ADDR 0x2000u
#define HUNT_ANIMAL_SLOTS 2u
#define HUNT_MAX_KILLS 4u
'''+part('typedef struct __attribute__((packed)) HuntAnimal {','static HuntAnimal animals')+'''
static HuntAnimal animals[2],corpses[6];static OregonHuntField hunt_field;
static OregonHuntProjectile projectile;static uint8_t hunt_aim,hunt_walk_phase;
static uint8_t rowbuf[12],spritebuf[84],ram[65536],rng[6],kills,mid,late,early;
static OregonHuntHunter hunter;static uint8_t hunt_kills;static OregonHuntResult result;static const uint8_t *blob;
static void OregonCacheRead(uint16_t offset,void *out,uint16_t n){memcpy(out,blob+(uint16_t)(offset-OTCACHE_UZEBLOB_OFFSET),n);}
static uint8_t A2HgrFramebufferBank(void){return 0;}
static uint16_t A2HgrFramebufferAddress(void){return 0;}
static void SpiRamWriteFrom(uint8_t bank,uint16_t address,const void *data,uint16_t size){(void)bank;memcpy(ram+address,data,size);}
static void SpiRamReadInto(uint8_t bank,uint16_t address,void *out,uint16_t size){(void)bank;memcpy(out,ram+address,size);}
'''+part('static const uint8_t hunt_orig_delay_base','static uint8_t hunt_live_updates')+part('static uint8_t hunt_live_updates','static uint16_t hunt_fields')+part('static uint16_t hunt_rand_range','static void hunt_render_off')+part('static void hunt_load_background','static uint8_t direct_joy_aim')+part('static uint16_t exact_class_raw_meat','static uint8_t hunter_blocked')+part('static uint8_t hunter_blocked','static uint8_t hunt_apple_key')+'''
void start(const uint8_t *input,const uint8_t *basic,uint16_t timer,uint8_t region,uint8_t flags,uint16_t ammo){
 blob=input;memset(ram,0,sizeof(ram));memset(animals,0,sizeof(animals));memset(corpses,0,sizeof(corpses));memset(&projectile,0,sizeof(projectile));
 kills=0;mid=flags&1;late=(flags>>1)&1;early=(flags>>2)&1;
 result.bullets_left=ammo;result.raw_meat_score=0;result.aborted=0;
 OregonHuntRandomSeed(rng,basic,timer);OregonHuntFieldInitialize(&hunt_field,rng,region);
 hunt_load_background(&hunt_field);memset(&hunter,0,sizeof(hunter));hunter.period=1;OregonHuntHunterInitialize(&hunter,&hunt_field);hunt_aim=hunt_field.aim;hunt_walk_phase=0;
 for(uint8_t i=0;i<2;i++)set_retry(&animals[i],rng);
 draw_hunter(hunt_field.hunter_x,hunt_field.hunter_y,hunt_aim,0);
}
void step(uint8_t key){
 memcpy(ram,ram+0x2000,7680); /* Actual live loop restores prior dynamic sprites. */
 int16_t x=hunter.x;uint8_t y=hunter.y,aim=hunter.aim;hunt_kills=kills;
 uint8_t action=OregonHuntHunterTick(&hunter,key,hunter_blocked);
 if(action&HUNT_INPUT_ABORT){result.aborted=1;return;}
 hunt_field.hunter_x=hunter.x;hunt_field.hunter_y=hunter.y;hunt_aim=hunter.aim;hunt_walk_phase=hunter.phase;
 if((action&HUNT_INPUT_FIRE) && result.bullets_left && !projectile.active){result.bullets_left--;OregonHuntProjectileFire(&projectile,x,y,aim);}
 advance_projectile(&result,&kills,rng);
 for(uint8_t i=0;i<2;i++)animal_engine_tick(&animals[i],rng,kills,mid,late,early,1);
 for(uint8_t i=0;i<2;i++)draw_animal(&animals[i]);
 draw_hunter(hunt_field.hunter_x,hunt_field.hunter_y,hunt_aim,hunt_walk_phase);
 if(projectile.active){uint8_t dot[2]={3,3};draw_hgr_sprite(projectile.x,projectile.y,2,2,1,dot,0,2);}
}
void get_hunter(OregonHuntHunter *out){*out=hunter;}
void get_hgr(uint8_t *out){memcpy(out,ram,7680);}
void get(HuntAnimal *out,uint8_t *seed,OregonHuntProjectile *shot,uint16_t *numbers){
 memcpy(out,animals,sizeof(animals));memcpy(seed,rng,6);*shot=projectile;
 numbers[0]=result.bullets_left;numbers[1]=result.raw_meat_score;numbers[2]=kills;
}
'''
 c=Path(directory)/'hunt.c';c.write_text(wrapper);so=Path(directory)/'hunt.so'
 subprocess.run(['cc','-std=c99','-shared','-fPIC','-I',str(ROOT),str(c),*[str(ROOT/n) for n in ('hunt_random.c','hunt_field.c','hunt_projectile.c','hunt_hunter.c')],'-o',str(so)],check=True)
 return C.CDLL(str(so))
