"""CUzeBox cycle comparison of player-draw control code with identical mock leaves.

Uses the production C optimization flags and the same external-call boundary.
This measures orchestration overhead, not complete rendered frame time.
"""
from pathlib import Path
import json,re,shlex,socket,struct,subprocess,time,zlib
import check_emulator as em
ROOT=em.ROOT;OUT=ROOT/'build/asm-player-draw/bench';OUT.mkdir(exist_ok=True)
def unix(p):return '/mnt/'+p.drive[0].lower()+str(p)[2:].replace('\\','/')
source=(ROOT/'tests/player_draw_test.c').read_text()
names=('SpecialDraw','PlayerRenderSwap','PreviewLocal','RenderCheckpoint','RenderResume','HeroSlots','SpiReadSmall1','MonoTile','PlayerHurt','ComposeHeroRows','ShotReserve','DrawShots','HudUpdate')
for name in names:source=re.sub(r'(void|u8) '+name+r'\(',r'\1 __attribute__((noinline)) '+name+'(',source)
for name,call in (('reference','PlayerSpritesDrawReference'),('native','PlayerSpritesDraw')):
 source=source.replace(call+'();',f'asm volatile(".global draw_{name}_begin\\ndraw_{name}_begin:" ::: "memory");'+call+f'();asm volatile(".global draw_{name}_end\\ndraw_{name}_end:" ::: "memory");')
(OUT/'test.c').write_text(source)
(OUT/'player_draw_reference.inc').write_text((ROOT/'build/asm-player-draw/player_draw_reference.inc').read_text())
plan=(ROOT/'build/uzenet-default/compile-wsl.sh').read_text().splitlines()
args=shlex.split(next(s for s in plan if ' -c ' in s and '-o Gauntlet.o' in s))
flags=[s for s in args if s.startswith(('-f','-m','-O'))]
subprocess.run(['wsl.exe','--exec','avr-gcc',*flags,'-g','-Wl,--relax','-DGAUNTLET_TAS_COMPAT=0','-DGAUNTLET_LOCAL_PREVIEW=1','-DGAUNTLET_DEADLINE_YIELD=1',
 '-I'+unix(OUT),unix(OUT/'test.c'),unix(ROOT/'player-draw.S'),'-o',unix(OUT/'test.elf')],check=True)
subprocess.run(['wsl.exe','--exec','avr-objcopy','-O','binary','-R','.eeprom',unix(OUT/'test.elf'),unix(OUT/'test.bin')],check=True)
symbols=subprocess.check_output(['wsl.exe','--exec','avr-nm','-n',unix(OUT/'test.elf')],text=True)
(OUT/'Gauntlet.sym').write_text(symbols)
sym={v[2]:int(v[0],16) for line in symbols.splitlines() if len(v:=line.split())==3}
code=(OUT/'test.bin').read_bytes();header=bytearray((ROOT/'default/GAUNT128.UZE').read_bytes()[:512])
struct.pack_into('<I',header,8,len(code));struct.pack_into('<I',header,334,zlib.crc32(code))
(OUT/'GAUNT128.UZE').write_bytes(header+code)
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(OUT/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nResidentBootloader=0\nFrameRateLimiter=0\nSystemMessages=0\nAudioMasterVolume=0\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
log=(OUT/'emulator.log').open('w');proc=subprocess.Popen([str(ROOT/'default/cuzebox.exe'),str(OUT/'GAUNT128.UZE')],cwd=OUT,startupinfo=startup,stdout=log,stderr=log)
api=None
try:
 em.OUT=OUT
 for _ in range(200):
  try:api=em.Api(port,skip_frontend=False,resident_bootloader=False);break
  except OSError:time.sleep(.1)
 assert api
 api.command('LOAD_ROM WAIT '+(OUT/'GAUNT128.UZE').as_posix())
 def run(label):api.command(f'RUN_TO {sym[label]//2}');api.wait();return api.command('READ_REGS')['cycle']
 rows=[]
 for i in range(64):
  a=run('draw_reference_begin');b=run('draw_reference_end')
  c=run('draw_native_begin');d=run('draw_native_end')
  rows.append(dict(case=i,reference=b-a,native=d-c,saved=(b-a)-(d-c)))
 run('test_done')
 assert api.memory('SRAM',sym['passed'],1)==b'\1',api.memory('SRAM',sym['failure'],2)
 report=dict(passed=True,cases=rows,total_reference=sum(r['reference'] for r in rows),total_native=sum(r['native'] for r in rows),scope=__doc__)
 report['saved_cycles']=report['total_reference']-report['total_native']
 (OUT/'cycles.json').write_text(json.dumps(report,indent=2)+'\n')
 print({k:v for k,v in report.items() if k not in ('cases','scope')})
finally:
 if api:api.close()
 if proc.poll() is None:proc.terminate()
 proc.wait();log.close()
