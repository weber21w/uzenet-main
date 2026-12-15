"""Measure production-ROM raster fields in a repeated four-rabbit spring scene.

Requires native cc and CUZEBOX_SOURCE (the same checkout as run_avr_game_core).
Only a copied emulator core is instrumented. No game source/ROM is changed.
"""
from pathlib import Path
import argparse,hashlib,json,os,shutil,subprocess

root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser()
parser.add_argument('--steps',type=int,default=4000)
args=parser.parse_args()
assert args.steps>0
out=root/'tests/build/spring-stress';out.mkdir(parents=True,exist_ok=True)
src=Path(os.environ['CUZEBOX_SOURCE']);core=out/'core';core.mkdir(exist_ok=True)
for p in src.glob('*.h'):shutil.copyfile(p,core/p.name)
names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_ctr.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c']
for n in names:shutil.copyfile(src/n,core/n)
stub=core/'stub/SDL2';stub.mkdir(parents=True,exist_ok=True);(stub/'SDL.h').write_text('typedef union {unsigned type;} SDL_Event;\n')
symbols={a[2]:int(a[0],16) for line in (root/'tests/build/release-symbols.txt').read_text().splitlines() if len(a:=line.split())==3}
mapping={'S_STAGE':'jnb_un_stage','S_LOADED':'jnb_audio_loaded','S_ENABLED':'player_enabled','S_TEAMS':'teams','S_PLAYER':'player','S_SPRING':'jnb_spring_frame','S_SHOWN':'jnb_spring_shown','S_UNDER':'jnb_audio_underruns','S_LOADING':'m18_loading_raster','S_SPRITES':'jnb_m18_sprites','S_HOLD':'jnb_bot_hold','S_ROAM':'jnb_bot_roam','S_DIST':'jnb_bot_dist','S_SEED':'jnb_bot_seed','S_TICK':'jnb_spring_tick'}
header=''.join(f'#define {k} {symbols[v]&4095}\n' for k,v in mapping.items())
header+=f'#define PC_STEP {symbols["JnbStepGame"]//2}\n#define PC_COMMIT {symbols["jnb_commit_render_state_m18"]//2}\n'
# Default descriptor: 16-bit x/y, width/height, two strides, three pointers,
# flags and view-mask (16 bytes on AVR).
header+='#define SPRITE_BYTES 16\n'
(core/'spring_symbols.h').write_text(header)
p=core/'cu_avr_n.h';s=p.read_text();needle=' /* GDB stuff should be added here later */'
assert needle in s
s=s.replace(needle,' extern void jnb_spring_stress_hook(unsigned); extern unsigned jnb_spring_stress_stop;\n if((cpu_state.pc&32767U)=='+str(symbols['JnbStepGame']//2)+'U || (cpu_state.pc&32767U)=='+str(symbols['jnb_commit_render_state_m18']//2)+'U)jnb_spring_stress_hook(cpu_state.pc&32767U);\n if(jnb_spring_stress_stop){ UPDATE_HARDWARE; return; }\n'+needle,1)
p.write_text(s)
# The normal SNES controller emulator is real; unused peripheral APIs are inert.
stubs=(root/'tools/spring_stress_stubs.c').read_text()
(core/'stubs.c').write_text(stubs)
runner=out/'runner'
subprocess.run(['cc','-O2','-w','-I'+str(core),'-I'+str(core/'stub'),str(root/'tools/spring_stress.c'),*[str(core/n) for n in names],str(core/'stubs.c'),'-o',str(runner)],check=True)
sd=out/'sd';sd.mkdir(exist_ok=True);rom=sd/'JUMPNBMP.UZE';shutil.copyfile(root/'default/JUMPNBMP.UZE',rom)
reports=[]
for skip,label in ((0,'animated'),(1,'control')):
    with (out/f'{label}.log').open('w') as log:
        result=subprocess.run([str(runner),str(rom),str(args.steps),str(skip),str(out/f'{label}.csv'),str(out/label)],cwd=sd,text=True,stdout=subprocess.PIPE,stderr=log,check=True)
    report=json.loads(result.stdout);report['scenario']=label;reports.append(report)
    (out/f'{label}.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
report={'rom_sha256':hashlib.sha256(rom.read_bytes()).hexdigest(),'build':json.loads((root/'official-rom.json').read_text())['build'],'fixture':f'Four same-team rabbits: neutral P0 starts at x=144 y=208 and follows natural spring physics. Before each step, three shadow rabbits copy P0 state with x offsets 2,4,6 pixels, then execute their own real bot input and physics. No periodic P0/camera resets. 120 simulation steps warmup; count complete fields in the following {args.steps}-step window, discarding partial boundary fields. Stop both runs at step {120+args.steps} before the next game update. 4 MiB SPI RAM. Control skips only spring VRAM pointer updates in emulator; collision and animation timers remain active.','results':reports}
report['simulation_hash_match']=reports[0]['final_world_hash']==reports[1]['final_world_hash']
report['all_four_visible']=all(r['other_sprite_commits']==0 for r in reports)
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n')
assert report['simulation_hash_match'],report
assert report['all_four_visible'],report
