#!/usr/bin/env python3
"""Continuously compare production actor ticks with the original idle hunt."""
import ctypes as C,json,subprocess,tempfile
from pathlib import Path
from verify_hunt_spawn import Animal
from verify_hunt_field import Field
ROOT=Path(__file__).resolve().parents[1]
def main():
 src=(ROOT/'hunting_game.c').read_text()
 def part(a,b):return src[src.index(a):src.index(b)]
 wrapper='''#include <stdint.h>
#include <string.h>
#include "hunt_random.h"
#include "hunt_field.h"
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
#define HUNT_ORIG_SPECIES 6u
#define HUNT_MAX_KILLS 4u
#define HUNT_ANIMAL_SLOTS 2u
#define HUNT_W 280
#define HUNT_H 192
'''+part('typedef struct __attribute__((packed)) HuntAnimal {','static HuntAnimal animals')+'''
static HuntAnimal animals[2],corpses[6];static OregonHuntField hunt_field;
static uint8_t rng[6];
'''+part('static const uint8_t hunt_orig_delay_base','static uint8_t hunt_live_updates')+part('static uint16_t hunt_rand_range','static void hunt_render_off')+part('static uint8_t eligible_species','static uint8_t direct_joy_aim')+'''
void start(const uint8_t *basic,uint16_t timer){
 OregonHuntRandomSeed(rng,basic,timer);OregonHuntFieldInitialize(&hunt_field,rng,0);
 memset(animals,0,sizeof(animals));for(uint8_t i=0;i<2;i++)set_retry(&animals[i],rng);
}
void step(void){for(uint8_t i=0;i<2;i++)animal_engine_tick(&animals[i],rng,0,0,0,1,1);}
void get(HuntAnimal *out,uint8_t *seed){memcpy(out,animals,sizeof(animals));memcpy(seed,rng,6);}
'''
 wrapper+='\nvoid configure(const HuntAnimal *actor,const OregonHuntField *field,const uint8_t *state){\n animals[0]=*actor;memset(&animals[1],0,sizeof(animals[1]));hunt_field=*field;memcpy(rng,state,6);\n}\nvoid actor_step(void){animal_engine_tick(&animals[0],rng,0,0,0,1,1);}\n'
 game=json.loads((ROOT/'tests/fixtures/hunt_original.json').read_text())
 with tempfile.TemporaryDirectory() as d:
  c=Path(d)/'motion.c';c.write_text(wrapper);so=Path(d)/'motion.so'
  subprocess.run(['cc','-std=c99','-shared','-fPIC','-I',str(ROOT),str(c),str(ROOT/'hunt_random.c'),str(ROOT/'hunt_field.c'),'-o',str(so)],check=True)
  lib=C.CDLL(str(so));lib.start.argtypes=[C.POINTER(C.c_uint8),C.c_uint16];lib.get.argtypes=[C.POINTER(Animal),C.POINTER(C.c_uint8)]
  lib.start((C.c_uint8*5).from_buffer_copy(bytes.fromhex(game['seed']['basic'])),game['seed']['timer'])
  for tick in game['ticks']:
   actors=(Animal*2)();state=(C.c_uint8*6)();lib.get(actors,state)
   assert bytes(state).hex()==tick['rng'],(tick['tick'],'rng',bytes(state).hex(),tick['rng'])
   raw=bytes.fromhex(tick['actor_state_edf7_ee3d'])
   def u(address,index):return raw[address-0xedf7+index]
   def word(address,index):return int.from_bytes(bytes((u(address,index),u(address+2,index))),'little',signed=True)
   for i,a in enumerate(actors):
    active=u(0xee0d,i)<128;count=a.move_countdown if a.active else a.retry_countdown
    assert (bool(a.active),count)==(active,u(0xee2d,i)),(tick['tick'],i,'active/count',bool(a.active),count,active,u(0xee2d,i))
    if active:
     actual=(a.species,a.x,a.y,a.dx,a.dy,a.frame,a.move_period,a.flip)
     expected=(u(0xee0d,i),word(0xee0f,i),word(0xee13,i),word(0xee1f,i),word(0xee23,i),u(0xee29,i),u(0xee27,i),u(0xee2b,i)>>7)
     assert actual==expected,(tick['tick'],i,actual,expected)
   lib.step()
  collision=json.loads((ROOT/'tests/fixtures/hunt_collision_original.json').read_text())
  fields=json.loads((ROOT/'tests/fixtures/hunt_field_original.json').read_text())['cases']
  lib.configure.argtypes=[C.POINTER(Animal),C.POINTER(Field),C.POINTER(C.c_uint8)]
  lib.OregonHuntFieldInitialize.argtypes=[C.POINTER(Field),C.POINTER(C.c_uint8),C.c_uint8]
  lib.OregonHuntRandomSeed.argtypes=[C.POINTER(C.c_uint8),C.POINTER(C.c_uint8),C.c_uint16]
  for index,case in enumerate(collision['cases']):
   f=Field();original=fields[case['field']];state=(C.c_uint8*6)()
   lib.OregonHuntRandomSeed(state,(C.c_uint8*5).from_buffer_copy(bytes.fromhex(original['basic'])),original['timer'])
   lib.OregonHuntFieldInitialize(C.byref(f),state,original['region'])
   actor=Animal()
   for key,value in case['before'].items():setattr(actor,key,value)
   state[:]=bytes.fromhex(case['rng_before']);lib.configure(C.byref(actor),C.byref(f),state);lib.actor_step()
   actors=(Animal*2)();lib.get(actors,state);actual={key:getattr(actors[0],key) for key in case['after']}
   if not actors[0].active:actual['move_countdown']=actors[0].retry_countdown
   assert actual==case['after'],(index,case,actual)
   assert bytes(state).hex()==case['rng_after'],(index,'collision RNG',case,bytes(state).hex())
 report={'status':'PASS','continuous_ticks':len(game['ticks']),'original_collision_boundary_cases':len(collision['cases']),'later_state_or_rng_injections':0,'scope':'Idle original hunt actor/RNG state, not projectile or frame timing equivalence'}
 (ROOT/'tests/results/hunt_motion_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
