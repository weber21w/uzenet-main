"""Source-derived Alpha Counter gameplay regression with provenance."""
import hashlib,json,subprocess,struct
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
subprocess.run(['C:/mingw32/bin/gcc.exe','-std=c99','-Wall','-Wextra','-Werror','-O2','tools/test_alpha_counters.c','-o','build/test_alpha_counters.exe'],cwd=R,check=True)
r=subprocess.run([str(R/'build/test_alpha_counters.exe')],cwd=R,capture_output=True,text=True,timeout=30)
print(r.stdout+r.stderr);r.check_returncode()
paths=['tools/test_alpha_counters.c','tools/test_next_specials.c','fifo_display/game.c','fifo_display/game.h','fifo_display/sequence_moves.h','fifo_display/fighter_registry_data.h','tools/export_fighter_registry.py','tools/prepare_alpha_counters.py']
meta=json.loads((O/'assets.json').read_text());pack=(O/'WALK.DAT').read_bytes()
for fighter,definition in zip(json.loads((R/'assets/fighters.json').read_text()),meta['fighter_registry']):
 name=fighter.get('key',fighter['name'].lower());path=f'build/recovered-combat/alpha-{name}.json';paths.append(path)
 source=json.loads((R/path).read_text());bank=definition[1];combat=definition[3]
 for kind,(first,count) in enumerate(source['profiles']):
  start,length=struct.unpack_from('<HH',pack,bank+(96+kind)*4);assert count==length
  for n in range(count):
   pose,lift,dx,flags,shape=source['frames'][first+n]
   actual=struct.unpack_from('<BBbBB',pack,bank+392+(start+n)*5)
   assert actual[:4]==(pose,lift,dx,flags)
   assert pack[bank+combat+actual[4]*31:bank+combat+(actual[4]+1)*31]==bytes(source['combat'][shape])
 for filename,digest in source['source_sha256'].items():
  capture=R/f'build/reference-timing/alpha-counter-{name}'/filename
  assert hashlib.sha256(capture.read_bytes()).hexdigest()==digest
 if name=='dhalsim':
  original=json.loads((R/'build/recovered-combat/dhalsim.json').read_text())
  data=(R/'build/recovered-combat/dhalsim.bin').read_bytes();old=original['shot_offset'];new=definition[4]
  for n in range(9*256):
   before=struct.unpack_from('<H',data,old+n*2)[0]
   after=struct.unpack_from('<H',pack,bank+new+n*2)[0]
   assert after-new==before-old
  assert pack[bank+new+4608:bank+new+len(data)-old]==data[old+4608:]
report=dict(passed=True,output=r.stdout.strip(),sha256={p:hashlib.sha256((R/p).read_bytes()).hexdigest() for p in paths})
(O/'alpha-counter-checks.json').write_text(json.dumps(report,indent=2))
