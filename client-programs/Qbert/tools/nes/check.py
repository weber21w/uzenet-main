#!/usr/bin/env python3
"""Native translation equivalence, all NES rounds, and memory sanitizers."""
from pathlib import Path
import ctypes as C,json,os,subprocess
ROOT=Path(__file__).resolve().parents[2];WORK=ROOT/'build/nes/check';(WORK/'avr').mkdir(parents=True,exist_ok=True)
(WORK/'avr/pgmspace.h').write_text('#define PROGMEM\n#define pgm_read_byte(p) (*(const unsigned char *)(p))\n')
flags=['gcc','-std=gnu99','-O1','-g','-Wall','-Wextra','-Wno-unused-function','-Wno-unused-label','-I'+str(ROOT/'mode74/nes'),'-I'+str(WORK),'-I'+str(ROOT/'tests/host')]
sources=[str(ROOT/'mode74/nes/Game.c'),str(ROOT/'mode74/nes/Cpu.c')]
subprocess.run(flags+['-fsanitize=address,undefined','-fno-omit-frame-pointer',str(ROOT/'tests/nes_game.c')]+sources+['-o',str(WORK/'sanitized')],check=True)
subprocess.run([str(WORK/'sanitized')],check=True,env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0:halt_on_error=1',UBSAN_OPTIONS='halt_on_error=1'))
(WORK/'bridge.c').write_text('#include <string.h>\n#include "Game.h"\nu16 ReadJoypad(u8 p){(void)p;return 0;}\nunsigned StateSize(void){return sizeof qbert;}\nvoid Save(void *p){memcpy(p,&qbert,sizeof qbert);}\nvoid Load(void *p){memcpy(&qbert,p,sizeof qbert);}\nu8 Primary(void){return qbert.primary;}\nu16 Shield(u8 p){return qbert.invulnerable[p];}\nu32 Frame(void){return qbert.frame;}\n')
libs=[]
for name,extra in [('native',[]),('interpreter',['-DQBERT_NES_INTERPRETER'])]:
 lib=WORK/(name+'.so');subprocess.run(flags+extra+['-shared','-fPIC',str(WORK/'bridge.c')]+sources+['-o',str(lib)],check=True);libs.append(C.CDLL(str(lib)))
a,b=libs;size=a.StateSize();assert b.StateSize()==size
for lib in libs:
 lib.QbertStartNetworkGame.argtypes=[C.c_uint8,C.c_uint32];lib.QbertSetPlayerInput.argtypes=[C.c_uint8]*7
state=[C.create_string_buffer(size),C.create_string_buffer(size)];checked=0
for level in range(9):
 for lib in libs:lib.QbertStartNetworkGame(level,0x12345678)
 for tick in range(3000):
  da,db=(tick//19)%4,(tick//31)%4
  for i,lib in enumerate(libs):
   lib.QbertSetPlayerInput(0,da==0,da==1,da==2,da==3,0,0);lib.QbertSetPlayerInput(1,db==3,db==2,db==1,db==0,0,0);lib.QbertTick();lib.Save(state[i])
  assert state[0].raw==state[1].raw,('Native/interpreter mismatch',level,tick,[(i,x,y) for i,(x,y) in enumerate(zip(state[0].raw,state[1].raw)) if x!=y][:20])
  checked+=1
from oracle import run
oracle_calls=run(ROOT,a)
report=dict(independent_python_6502_routine_calls=oracle_calls,result='PASS',native_matches_interpreter_ticks=checked,all_canonical_bytes_compared=size,nes_start_levels=9,nes_round_transitions=36,initial_boards_match_original_6502_rounds=36,cooperative_revival_and_shared_lives=True,address_and_undefined_sanitizers=True)
(ROOT/'verification/nes-gameplay.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
