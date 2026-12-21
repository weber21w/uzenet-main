"""Pack the tested candidate in isolation; never replace default or publish."""
import hashlib,json,os,re,shutil,struct,subprocess,zlib
from pathlib import Path
R=Path(__file__).resolve().parents[1]
BASE=Path(os.environ.get('SFA2_ASSET_BASE',R/'build/audio-fifo'))
C=Path(os.environ.get('SFA2_ROLLBACK_OUT',R/'build/rollback-gcc7'))
O=Path(os.environ.get('SFA2_ROLLBACK_RELEASE',R/'build/rollback-release'));O.mkdir(exist_ok=True)
memory=json.loads((C/'memory.json').read_text());code=(C/'SFA2-walk.bin').read_bytes()
assert memory['flash_bytes']==len(code)<=61440
assert memory['code_sha256']==hashlib.sha256(code).hexdigest()
check_name=os.environ.get('SFA2_ROLLBACK_CHECK','network-game-checks.json')
checks=json.loads((C/check_name).read_text())
assert checks['passed'] and checks['rollback'] and checks['code_sha256']==memory['code_sha256']
assert sum(checks['repair_counts'])>0 and min(s['gap_bytes'] for s in checks['stack'])>=32
shutil.copyfile(C/'SFA2-walk.hex',O/'SFA2.hex')
for name in ['SFA2-walk.bin','SFA2-walk.sym','SFA2-walk.hex']:
    shutil.copyfile(C/name,O/name)
shutil.copyfile(BASE/'assets.json',O/'assets.json')
properties=(BASE/'gameinfo.properties').read_text()
properties=re.sub(r'^name=.*$', 'name=Street Fighter Alpha 2', properties, flags=re.M)
properties=re.sub(r'^dependency=.*$', 'dependency=SFA2.DAT', properties, flags=re.M)
(O/'gameinfo.properties').write_text(properties)
data=BASE/'WALK.DAT';dependency=O/'SFA2.DAT'
if not dependency.exists():os.link(data,dependency)
packrom=Path(os.environ.get('PACKROM') or R.parents[1]/('tools/packrom/packrom.exe' if os.name=='nt' else 'tools/packrom/packrom'))
subprocess.run([str(packrom),'SFA2.hex','SFA2.uze','gameinfo.properties'],cwd=O,check=True)
blob=(O/'SFA2.uze').read_bytes();payload=data.read_bytes()
assert blob[:7]==b'UZEBOX\1' and struct.unpack_from('<I',blob,8)[0]==len(code)
assert blob[512:512+len(code)]==code and struct.unpack_from('<I',blob,334)[0]==zlib.crc32(code)
assert blob[512+len(code):61952]==b'\xff'*(61440-len(code))
assert struct.unpack_from('<I',blob,405)[0]==len(payload) and blob[61952:]==payload
report=dict(passed=True,build=int(os.environ.get('SFA2_RELEASE_BUILD','4')),room_rom_id='SFA2NET1',sha256=hashlib.sha256(blob).hexdigest(),
            code_sha256=hashlib.sha256(code).hexdigest(),data_sha256=hashlib.sha256(payload).hexdigest(),
            flash_bytes=len(code),file_bytes=len(blob),memory=memory,avr_checks=checks,published=False)
(O/'verification.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k not in ('memory','avr_checks')},indent=2))
