"""Compare active ES actions and whole scheduling against exact retained C."""
import argparse,json,subprocess,re,shutil
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--modes',nargs='+',choices=['grid','random','edges','scheduler'],default=['grid','random','edges','scheduler'])
p.add_argument('--build-dir',type=Path,default=ROOT/'default/native/es-actions37')
p.add_argument('--batch-size',type=int,default=2048)
a=p.parse_args();b=a.build_dir.resolve();(b/'kernel').mkdir(parents=True,exist_ok=True)
native=ROOT/'default/native'
for name in ('joust_ram_translate.S','joust_asm_offsets.h'):
 shutil.copy2(native/'kernel'/name,b/'kernel'/name)
for name in ('native_symbols.h','video_config.h'):
 shutil.copy2(native/name,b/name)
shutil.copytree(native/'headless_include',b/'headless_include',dirs_exist_ok=True)
source=(ROOT/'src/wave.c').read_text()
def body(text,name):
 match=re.search(r'^(?:static )?(?:u8|bool|void) '+name+r'\([^)]*\)\s*\{',text,re.M);assert match,name
 depth=1;end=match.end()
 while depth:depth+=(text[end]=='{')-(text[end]=='}');end+=1
 return text[match.start():end]
names=['GetESSchedulerStartSlot','GetCancelledESRoutineIndex','ESRoutineIndexIsDelayed','EncodeESNextRoutineDelayIndex','EncodeESThisRoutineDelayIndex','DecodeESDelayedRoutineIndex','StepESRoutineTimer','ESDelayTimerExpired','CancelESRoutine','ScheduleNextESRoutine','ScheduleThisRoutineAgainAfterDelay']
begin=source.index('static void StartLavaRiseRoutine');end=source.index('\n#endif',begin)
reference=body((ROOT/'src/game.c').read_text(),'ReturnRandInAWithCarry')+'\n'
reference+='\n'.join(body(source,n) for n in names)+'\n'+source[begin:end]+'\n'+body(source,'ESRoutineScheduler')+'\n'
(b/'kernel/es_actions_reference.h').write_text('/* Verbatim C from source; no manually translated oracle. */\n'+reference)
emulator=Path('/mnt/c/cuzebox-dev-green-led');runner=b/'es_actions_cycle_check'
sources=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_ctr.c','cu_multitap.c','cu_vdev.c','cu_uart.c']
subprocess.run(['gcc','-std=gnu17','-O2','-ffunction-sections','-fdata-sections','-DHEADLESS=1','-DFLAG_NOCONSOLE=1','-DFLAG_SELFCONT=1','-DENABLE_ESP=1','-DENABLE_DEBUGGER=1','-DENABLE_MEMORY_TRACE=1','-I'+str(b/'headless_include'),'-I'+str(emulator),'-I'+str(b),'-I'+str(ROOT/'include'),str(ROOT/'tests/native_video_headless.c'),*[str(emulator/name) for name in sources],'-Wl,--gc-sections','-o',str(runner)],check=True)
reports=[]
for mode in a.modes:
 total={'grid':9216,'random':8192,'edges':4096,'scheduler':2048}[mode]
 for start in range(0,total,a.batch_size):
  count=min(a.batch_size,total-start);elf=b/f'es_actions_{mode}_{start}.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
  flags=['-mmcu=atmega644','-Os','-DJOUST_NATIVE_VIDEO=1','-ffunction-sections','-fdata-sections','-I'+str(ROOT/'include'),'-I'+str(b/'kernel'),f'-DENEMY_{mode.upper()}_TEST=1',f'-DENEMY_CASE_START={start}',f'-DENEMY_CASE_COUNT={count}']
  subprocess.run(['avr-gcc',*flags,str(ROOT/'tests/native_es_actions_avr.c'),str(ROOT/'src/tables.c'),str(ROOT/'tools/native_es_scheduler_avr.S'),str(ROOT/'tools/native_es_actions_avr.S'),str(ROOT/'tools/native_random_avr.S'),str(b/'kernel/joust_ram_translate.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
  subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
  sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
  result=subprocess.run([str(runner),str(hexfile),str(sym['enemy_result']),'critical',str(dump),str(sym['enemy_marker']&4095)],capture_output=True,text=True)
  print(mode,start,result.stdout,end='',flush=True)
  if result.stderr:print(result.stderr,end='',flush=True)
  if result.returncode and dump.exists():
   mem=dump.read_bytes()
   def read16(name):return int.from_bytes(mem[sym[name]&4095:(sym[name]&4095)+2],'little')
   actual=mem[sym['ram']&4095:(sym['ram']&4095)+1213];expected=mem[sym['expected']&4095:(sym['expected']&4095)+1213]
   print(dict(mode=mode,case=start+read16('enemy_case'),difference=read16('enemy_difference'),c_vs_asm=[(i,actual[i],expected[i]) for i in range(1213) if actual[i]!=expected[i]][:32]),flush=True)
  result.check_returncode()
  timing=json.loads(re.search(r'AVR critical cycles (\{[^\n]+\})',result.stdout)[1]);assert timing['cases']==count
  reports.append(dict(mode=mode,start=start,cases=count,mismatches=0,cycles={k:timing[k] for k in ('asm','c')},max_cycles={k:timing[k+'_max'] for k in ('asm','c')}))
suites=[]
for mode in a.modes:
 rows=[r for r in reports if r['mode']==mode];totals={k:sum(r['cycles'][k] for r in rows) for k in ('asm','c')}
 suites.append(dict(mode=mode,cases=sum(r['cases'] for r in rows),mismatches=0,cycles=totals,reduction_percent=round(100*(1-totals['asm']/totals['c']),1)))
report=dict(cases=sum(r['cases'] for r in reports),ram_bytes_per_case=1213,mismatches=0,oracle='verbatim retained C actions, scheduler and RNG',full_ram_and_carry=True,callback_trace_and_clobber=True,all_256_indices_18_slots_2_callback_modes=True,timing_source='emulator absolute-cycle markers; includes RAM translation and prior native scheduler/RNG',suites=suites,batches=reports)
(b/'es-actions-assembly-verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
