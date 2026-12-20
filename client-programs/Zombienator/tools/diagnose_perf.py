from avr_test_utils import *
a,p,log=launch(R/'build/perf/diagnose',R/'build/PERF.UZE')
try:
 s=symbols(R/'build/PERF.elf')
 for name in ['main','ZPresent','ZSnapshotInit','ritual','perf_start']:
  a.command(f'RUN_TO {s[name]//2}')
  time.sleep(2);state=a.command('GET_STATE');print(name,state,a.command('READ_REGS'),flush=True)
  if not state['paused']:
   a.command('PAUSE');print(a.command('CALLSTACK 12'),flush=True)
   print('IO',a.memory('IO',0x44,11).hex(),flush=True);break
finally:close(a,p,log)
