"""Refresh a same-size interaction bank, then rebuild through PackRom."""
import re,json,hashlib,shutil,subprocess,sys
from pathlib import Path
from export_interactions import generate
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';B=R/'build/command-recovery-pre-strength-validation';B.mkdir(exist_ok=True)
for p in O.glob('*checks.json'):shutil.copy2(p,B/p.name)
shutil.copy2(R/'fifo_display/game.c',B/'game.c')
old=bytes(map(int,re.search(r'interaction_data\[\]=\{(.*?)\}',(R/'fifo_display/interaction_data.h').read_text()).group(1).split(',')))
address=int(re.search(r'INTERACTION_OFFSET (\d+)',(O/'interaction_assets.h').read_text()).group(1))
archive=bytearray((O/'WALK.DAT').read_bytes());assert archive[address:address+len(old)]==old
before=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest();new=generate(O,address);assert len(new)==len(old)
changes=[i for i,(a,b) in enumerate(zip(old,new)) if a!=b]
report=json.loads((O/'command-grab-source.json').read_text());allowed=[]
for p in report:
 if p['fighter']=='akuma' and p['move'] in (91,92,94,95):allowed.extend(range(p['profile'],p['profile']+15+p['updates']*8))
assert all(i in allowed for i in changes),changes
archive[address:address+len(new)]=new;(O/'WALK.DAT').write_bytes(archive)
(B/'scope.json').write_text(json.dumps(dict(rom_sha256=before,changed_interaction_bytes=len(changes),changed_profiles=[91,92,94,95],executable_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest()),indent=2))
subprocess.run([sys.executable,'tools/relink_fifo.py'],cwd=R,check=True)
assert hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest()==json.loads((B/'scope.json').read_text())['executable_sha256']
