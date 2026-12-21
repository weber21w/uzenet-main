"""Package an isolated AVR assembly checkpoint as one padded asset-bearing UZE."""
import argparse,hashlib,json,os,struct,subprocess,zlib
from pathlib import Path
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build',type=Path,required=True);p.add_argument('--assets',type=Path);a=p.parse_args();o=a.build.resolve();payload=((a.assets/'WALK.DAT')if a.assets else(o/'SFA2.DAT')if(o/'SFA2.DAT').exists()else R/'build/dialogue/assets/WALK.DAT').resolve();rom=(o/'SFA2-walk.bin').read_bytes()
assert len(rom)<=61440
for name in ('SFA2.DAT','WALK.DAT'):
 target=o/name
 if target.resolve()==payload:continue
 if target.is_symlink():target.unlink()
 if target.exists():assert target.read_bytes()==payload.read_bytes()
 else:target.symlink_to(payload)
properties=o/'gameinfo.properties';properties.write_text('name=Street Fighter Alpha 2\nauthor=Lee Weber(D3thAdd3r)\nyear=2026\nspiram=64\nesp8266=default\ndesc=Street Fighter Alpha 2\ndependency=SFA2.DAT\n')
packer=Path(os.environ.get('PACKROM',str(R.parents[1]/'tools/packrom/packrom')))
r=subprocess.run([str(packer),'SFA2-walk.hex','SFA2.uze',properties.name],cwd=o,capture_output=True,text=True);(o/'packrom.log').write_text(r.stdout+r.stderr);r.check_returncode()
u=(o/'SFA2.uze').read_bytes();data=payload.read_bytes()
assert u[:7]==b'UZEBOX\1' and struct.unpack_from('<I',u,8)[0]==len(rom)
assert u[512:512+len(rom)]==rom and u[512+len(rom):61952]==b'\xff'*(61440-len(rom))
assert struct.unpack_from('<I',u,334)[0]==zlib.crc32(rom)&0xffffffff
assert struct.unpack_from('<I',u,405)[0]==len(data) and u[61952:]==data
report=dict(passed=True,rom_sha256=hashlib.sha256(u).hexdigest(),packer=str(packer),flash_bytes=len(rom),file_bytes=len(u),dependency_bytes=len(data),dependency_offset=61952)
(o/'package-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
