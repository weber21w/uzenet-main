"""Compare standalone AVR bird initialization and spawn timer helpers with retained independent C."""
import argparse,json,subprocess,re
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--modes',nargs='+',choices=['matrix','mode','spawn','fast'],default=['matrix','mode','spawn','fast'])
p.add_argument('--build-dir',type=Path,default=ROOT/'default/native/bird-init42')
a=p.parse_args();b=a.build_dir.resolve();b.mkdir(parents=True,exist_ok=True);reports=[]
import shutil
native=ROOT/'default/native'
shutil.copytree(native/'kernel',b/'kernel',dirs_exist_ok=True)
shutil.copytree(native/'headless_include',b/'headless_include',dirs_exist_ok=True)
for name in ('native_symbols.h','video_config.h'):shutil.copy2(native/name,b/name)
# Exact C helpers, initialization and independent C RNG.
sources_text={name:(ROOT/f'src/{name}.c').read_text() for name in ('game','enemy_ai')}
def body(text,name):
 match=re.search(r'^(?:static )?(?:u8|bool|void) '+name+r'\([^)]*\)\s*\{',text,re.M);assert match,name
 depth=1;end=match.end()
 while depth:depth+=(text[end]=='{')-(text[end]=='}');end+=1
 return text[match.start():end]
ai=sources_text['enemy_ai'];game=sources_text['game']
constants='\n'.join(re.findall(r'^#define BIRD_SPAWN_.*$',ai,re.M))
primitives=['ClampBirdSpawnProgressionLevel','BirdSpawnTypeHasDifficultyTimer','BirdSpawnAIModeInputsAreValid','BuildBirdSpawnDifficultyTimerIndex']
names=['GetBirdSpawnProgressionValue','GetBirdSpawnTurnTimerBucket','GetBirdSpawnTurnTimerIndex','GetBirdSpawnAITimerBucket','GetBirdSpawnAITimerLo','GetBirdSpawnAITimerHi','GetBirdSpawnAIMode']
ref=constants+'\n'+'\n'.join(body(ai,name) for name in primitives+names)
ref+='\n'+body(game,'adc8')+'\n'+body(game,'SpawnNewBird')
for name in names+['SpawnNewBird']:ref=re.sub(r'\b'+name+r'\b','Reference'+name,ref)
ref=ref.replace('ReturnRandInAWithCarry(0u)','SpawnTestRandom(0u)')
ref+='\n'+body(game,'ReturnRandInAWithCarry').replace('ReturnRandInAWithCarry','ReferenceRandomCarry')+'\n'
(b/'kernel/init_reference.h').write_text(ref)
(b/'kernel/init_under_test.S').write_text((ROOT/'tools/native_bird_init_avr.S').read_text().replace('call ReturnRandInAWithCarry','call SpawnTestRandom'))
# Keep the cycle-trace runner private; do not replace video_check used elsewhere.
emulator=Path('/mnt/c/cuzebox-dev-green-led');runner=b/'bird_init_cycle_check'
sources=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_ctr.c','cu_multitap.c','cu_vdev.c','cu_uart.c']
subprocess.run(['gcc','-std=gnu17','-O2','-ffunction-sections','-fdata-sections','-DHEADLESS=1','-DFLAG_NOCONSOLE=1','-DFLAG_SELFCONT=1','-DENABLE_ESP=1','-DENABLE_DEBUGGER=1','-DENABLE_MEMORY_TRACE=1','-I'+str(b/'headless_include'),'-I'+str(emulator),'-I'+str(b),'-I'+str(ROOT/'include'),str(ROOT/'tests/native_video_headless.c'),*[str(emulator/name) for name in sources],'-Wl,--gc-sections','-o',str(runner)],check=True)
totals_by_mode=dict(matrix=65536,mode=4096,spawn=16384,fast=4096)
for mode,start,count in [(mode,start,min(2048,totals_by_mode[mode]-start)) for mode in a.modes for start in range(0,totals_by_mode[mode],2048)]:
 elf=b/f'bird_init_{mode}_{start}_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 flags=['-mmcu=atmega644','-Os','-DJOUST_NATIVE_VIDEO=1','-ffunction-sections','-fdata-sections','-I'+str(ROOT/'include'),'-I'+str(b/'kernel')]
 flags+=[f'-DENEMY_{mode.upper()}_TEST=1',f'-DENEMY_CASE_START={start}',f'-DENEMY_CASE_COUNT={count}']
 subprocess.run(['avr-gcc',*flags,str(ROOT/'tests/native_bird_init_avr.c'),str(ROOT/'src/tables.c'),str(b/'kernel/init_under_test.S'),str(ROOT/'tools/native_random_avr.S'),str(b/'kernel/joust_ram_translate.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 result=subprocess.run([str(runner),str(hexfile),str(sym['enemy_result']),'critical',str(dump),str(sym['enemy_marker']&4095)],capture_output=True,text=True)
 print(result.stdout,end='',flush=True)
 if result.stderr:print(result.stderr,end='',flush=True)
 if result.returncode and dump.exists():
  mem=dump.read_bytes()
  def read16(name):
   pos=sym[name]&4095;return int.from_bytes(mem[pos:pos+2],'little')
  actual=mem[sym['ram']&4095:(sym['ram']&4095)+1213]
  expected=mem[sym['expected']&4095:(sym['expected']&4095)+1213]
  print(dict(mode=mode,case=start+read16('enemy_case'),difference=read16('enemy_difference'),c_vs_asm=[(n,actual[n],expected[n]) for n in range(1213) if actual[n]!=expected[n]][:32]),flush=True)
 result.check_returncode();mem=dump.read_bytes()
 timing=json.loads(re.search(r'AVR critical cycles (\{[^\n]+\})',result.stdout)[1]);assert timing['cases']==count
 totals={kind:timing[kind] for kind in ('asm','c')}
 reports.append(dict(mode=mode,start=start,cases=count,mismatches=0,cycles=totals,max_cycles={kind:timing[kind+'_max'] for kind in ('asm','c')},reduction_percent=round(100*(1-totals['asm']/totals['c']),1)))
suites=[]
for mode in a.modes:
 entries=[r for r in reports if r['mode']==mode]
 totals={kind:sum(r['cycles'][kind] for r in entries) for kind in ('asm','c')}
 suites.append(dict(mode=mode,callback_trace_and_clobber=mode=='spawn',rng='same existing native RNG' if mode=='fast' else 'independent C/native RNG' if mode=='spawn' else 'none',cases=sum(r['cases'] for r in entries),mismatches=0,cycles=totals,reduction_percent=round(100*(1-totals['asm']/totals['c']),1)))
report=dict(cases=sum(r['cases'] for r in reports),ram_bytes_per_case=1213,mismatches=0,retained_c_init_oracle=True,callback_trace_and_clobber='spawn' in a.modes,independent_c_rng='spawn' in a.modes,fast_shared_native_rng='fast' in a.modes,timing_source="emulator_absolute_cycle_memory_markers",timer_prescaler_not_used=True,return_value_and_full_ram_compared=True,carry_compared=True,suites=suites,batches=reports)
(b/'bird-init-assembly-verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
