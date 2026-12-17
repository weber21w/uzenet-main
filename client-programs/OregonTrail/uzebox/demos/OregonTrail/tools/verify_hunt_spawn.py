#!/usr/bin/env python3
"""Compare production spawn RNG/order and countdown against original hunt draws."""
import ctypes as C,json,subprocess,tempfile,zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
class Animal(C.Structure):
 _pack_=1
 _fields_=[('x',C.c_int16),('y',C.c_int16),('dx',C.c_int16),('dy',C.c_int16)]+[(x,C.c_uint8) for x in ('species','frame','active','move_countdown','move_period','retry_countdown','flip')]
def main():
 src=(ROOT/'hunting_game.c').read_text()
 def part(a,b):return src[src.index(a):src.index(b)]
 # Compile the actual logical functions with host flash-read shims; no copied
 # RNG/spawn implementation is used as the oracle.
 wrapper='''#include <stdint.h>
#include "hunt_random.h"
#include "hunt_field.h"
#define HUNT_ANIMAL_SLOTS 2u
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
#define HUNT_ORIG_SPECIES 6u
#define HUNT_MAX_KILLS 4u
#define HUNT_W 280
#define HUNT_H 192
'''+part('typedef struct __attribute__((packed)) HuntAnimal {','static HuntAnimal animals')+'static HuntAnimal animals[2],corpses[6];static OregonHuntField hunt_field;\n'+part('static const uint8_t hunt_orig_delay_base','static uint8_t hunt_live_updates')+part('static uint16_t hunt_rand_range','static void hunt_render_off')+part('static uint8_t eligible_species','static uint8_t direct_joy_aim')+'''
void spawn( HuntAnimal *a,uint8_t *rng){try_spawn(a,rng,0,0,0,1,1);}
void tick(HuntAnimal *a,uint8_t *rng){animal_engine_tick(a,rng,0,0,0,1,1);}
'''
 game=json.loads((ROOT/'tests/fixtures/hunt_original.json').read_text());draws=game['range_calls'];checks=0
 with tempfile.TemporaryDirectory() as d:
  c=Path(d)/'spawn.c';c.write_text(wrapper);so=Path(d)/'spawn.so'
  subprocess.run(['cc','-std=c99','-shared','-fPIC','-I',str(ROOT),str(c),str(ROOT/'hunt_random.c'),str(ROOT/'hunt_field.c'),'-o',str(so)],check=True)
  lib=C.CDLL(str(so));args=[C.POINTER(Animal),C.POINTER(C.c_uint8)];lib.spawn.argtypes=args;lib.tick.argtypes=args;S=C.c_uint8*6
  for i,draw in enumerate(draws):
   if draw['limit']!=1000:continue
   state=S.from_buffer_copy(bytes.fromhex(draw['before']));a=Animal();lib.spawn(C.byref(a),state)
   if draw['result']%256<2:
    selection,delay,side,dy,y=draws[i+1:i+6]
    species=[3,4,5,2][selection['result']]
    assert (a.active,a.species,a.dx,a.dy,a.y,a.move_period,a.move_countdown)==(1,species,4 if side['result']&1 else -4,dy['result']-2,y['result'],[3,3,11,3,3,3][species]+delay['result'],0)
    assert bytes(state).hex()==y['after']
    # The DEC zero ->255 wrap causes precisely 255 idle ticks, followed by
    # movement on the 256th tick. No movement-period RNG draw occurs there.
    initial=(a.x,a.y);seed=bytes(state)
    for _ in range(255):lib.tick(C.byref(a),state)
    assert (a.x,a.y)==initial and a.move_countdown==1 and bytes(state)==seed
    lib.tick(C.byref(a),state)
    assert a.frame==1 and a.move_countdown==a.move_period and bytes(state)==seed
    checks+=1
   else:
    assert not a.active and a.retry_countdown==draws[i+1]['result']|1
    assert bytes(state).hex()==draws[i+1]['after']
 assert checks==6
 report={'status':'PASS','original_spawn_rolls':sum(d['limit']==1000 for d in draws),'successful_spawn_records':checks,
  'original_6502_quirks':['low-byte SBC carry determines spawn','Y indexes delay data for vertical range','zero countdown wraps to255 after spawn'],
  'scope':'Production spawn and countdown paths against original input-only hunt; scenery, full collision and projectile equivalence remain open'}
 (ROOT/'tests/results/hunt_spawn_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
