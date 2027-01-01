"""Diagnose the first write to the release stack reserve, without changing ROM."""
import json
from check_swipe import exercise as swipe

def exercise(api,symbols,reset):
 guard=symbols['__bss_end']&4095
 api.command('STACK_PROBE CLEAR');api.command('STACK_PROBE ON')
 api.command(f'WATCH SET 0 SRAM W {guard} {min(4095,guard+15)}')
 if guard+15>4095:api.command(f'WATCH SET 1 SRAM W 0 {guard+15-4096}')
 wait=api.wait
 def diagnose():
  wait();hit=api.command('WATCH HIT')
  # Keep the raw API evidence; a watch may represent a non-stack bad write.
  if hit.get('hit') or hit.get('valid') or hit.get('watchpoint_hit'):
   print('STACK GUARD HIT',json.dumps(hit),flush=True)
   for c in ('READ_REGS','CALLSTACK 32','STACK_PROBE STATUS','STACK 32'):print(c,json.dumps(api.command(c)),flush=True)
   raise AssertionError('first stack-reserve write captured')
 api.wait=diagnose
 print('STACK WATCH ARMED',json.dumps(api.command('WATCH HIT')),flush=True)
 try:
  result=swipe(api,symbols,reset)
  result['stack_probe']=api.command('STACK_PROBE STATUS')
  return result
 finally:
  print('FINAL STACK PROBE',json.dumps(api.command('STACK_PROBE STATUS')),flush=True)
  api.wait=wait;api.command('WATCH CLEAR ALL')
