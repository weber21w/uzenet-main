"""Diagnostic room-entry replay; full-run replay remains the acceptance check."""
from pathlib import Path
import sys
source=Path(__file__).with_name('check_tas.py').read_text()
source=source.replace("  first=rows[0]", """  saved_sp=api.command('READ_REGS')['sp']
  saved_return=api.memory('SRAM',(saved_sp+1)&4095,2)
  def redirect_room(name):
   api.command(f'WRITE_MEM SRAM {(saved_sp+1)&4095} '+' '.join(map(str,(sym[name]//2).to_bytes(2,'big'))))
   api.command('STEP_INTO');run(name)
   api.command('WRITE_MEM IO 93 '+str(saved_sp&255)+' '+str(saved_sp>>8))
  write('gauntlet_level',54)
  redirect_room('LoadLevel');write('game_frame',3717,2);api.command('WRITE_REG R24 0');api.command('WRITE_REG R25 0')
  redirect_room('MonstersInit');redirect_room('MonstersTick')
  api.command(f'WRITE_MEM SRAM {(saved_sp+1)&4095} '+' '.join(map(str,saved_return)))
  first=rows[0]""")
source=source.replace('first=rows[0]' , "write('gauntlet_level',54);write('player_upgrades',62)\n  first=rows[17410]")
start=source.index("  write('player_health',first['health'],2)")
end=source.index('  if args.work_limit',start)
block=source[start:end].replace('ram[','entry_ram[')
block+="  write('player_treasure',entry_ram[0xb6]+256*entry_ram[0xb8],2)\n"
source=source[:start]+"  entry_ram=ram[17410*2048:17411*2048]\n  api.command('WRITE_MEM SPIRAM 98624 '+' '.join(map(str,entry_ram[0x600:0x680])))\n"+block+source[end:]
source=source.replace('enumerate(rows[:args.ticks])','enumerate(rows[:0])')
source=source.replace('  continuation=[];next_actor_difference=None','  arrival={}\n  continuation=[];next_actor_difference=None')
source=source.replace('ready_tick=246','ready_tick=17410').replace('range(246,min(args.ticks,len(rows)-1))','range(17410,min(args.ticks,len(rows)-1))')
source=source.replace("  assert (read('gauntlet_level'),read('player_class'),read('player_px',2),read('player_py',2))==","  print('ROOM_ENTRY',read('gauntlet_level'),read('player_class'),read('player_px',2),read('player_py',2),flush=True)\n  assert (read('gauntlet_level'),read('player_class'),read('player_px',2),read('player_py',2))==")
source=source.replace("  report=dict(binary_sha256=", """  report=dict(binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),scope='Diagnostic replay normalized once at room entry; full TAS replay is required for acceptance.',continuation=continuation,next_difference=next((c for c in continuation if c['differences']),None))
  (out/'comparison.json').write_text(json.dumps(report,indent=2)+'\\n')
  (out/'actor-trace.json').write_text(json.dumps(actor_trace))
  print(json.dumps({k:v for k,v in report.items() if k!='continuation'},indent=2))
  return
  report=dict(binary_sha256=""")
exec(compile(source,str(Path(__file__).with_name('check_tas.py')),'exec'))


