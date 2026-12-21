"""Replay captured late renderer snapshots against the same resident assets.

Gameplay remains paused at a Row entry while installing a snapshot. Clear the
destination buffer so before/after pixel hashes compare identical starting data.
Exclusive foreground cycles exclude raster/interrupt/wait time; elapsed time is
reported separately because entry phase can differ across firmware versions.
"""
import hashlib,json
from combat_profile import collect

def replay(api,sym,out,identity,tag):
 source=json.loads((out/f'scene-deadlines-{identity}-tail-baseline.json').read_text())
 sizes={a[-1]:int(a[1],16) for l in (out/'SFA2-walk.sym').read_text().splitlines() if len(a:=l.split())==4}
 results=[]
 def run(label):api.command('STEP_INTO');api.command(f'RUN_TO {sym[label]//2}');api.wait()
 def write(n,data):
  for pos in range(0,len(data),128):api.command(f'WRITE_MEM SRAM {(sym[n]+pos)&4095} '+' '.join(map(str,data[pos:pos+128])))
 for index,scene in enumerate(source['scenes']):
  if 'renderer' not in scene:continue
  run('Rows' if 'Rows' in sym else 'Row')
  for n,h in scene['renderer'].items():
   data=bytes.fromhex(h)[:sizes[n]]
   assert len(data)==sizes[n],(n,len(data),sizes[n])
   write(n,data)
  write('hud_pending',b'\0\0')
  bank=int(scene['renderer']['back'],16)
  write('walk_front',(123-bank).to_bytes(2,'little'))
  zero=' '.join(['0']*256)
  cmds=[f'WRITE_MEM SPIRAM {bank*65536+p} {zero}' for p in range(0,25600,256)]
  for p in range(0,len(cmds),8):api.commands(cmds[p:p+8])
  start=api.command('READ_REGS')['cycle'];api.command('PROFILE CLEAR');api.command('PROFILE ON')
  run('walk_presented');elapsed=(api.command('READ_REGS')['cycle']-start)&0xffffffff
  prof=collect(api,out,elapsed,1,f'replay-{identity}-{index}-{tag}')
  excluded={'video scanout','audio ISR','sync/kernel ISR','field wait','SPI boundary checks / wait'}
  foreground=sum(x['cycles'] for x in prof['buckets'] if x['name'] not in excluded)
  pixels=api.memory('SPIRAM',bank*65536,25600)
  result=dict(scene=index,poses=scene['poses'],foreground_cycles=foreground,elapsed_cycles=elapsed,pixels_sha256=hashlib.sha256(pixels).hexdigest())
  if tag!='before':
   before=json.loads((out/f'replay-{identity}-before-checks.json').read_text())
   previous=next(x for x in before['scenes'] if x['scene']==index)
   assert previous['pixels_sha256']==result['pixels_sha256'],('replayed pixels',identity,index)
   result['foreground_saved_percent']=(1-foreground/previous['foreground_cycles'])*100
  results.append(result);print(result,flush=True)
 report=dict(passed=True,rom_sha256=hashlib.sha256((out/'SFA2.uze').read_bytes()).hexdigest(),source_rom_sha256=source['rom_sha256'],scenes=results)
 (out/f'replay-{identity}-{tag}-checks.json').write_text(json.dumps(report,indent=2))
 return report
