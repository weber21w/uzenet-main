"""Verify a title-only derivative of a fully checked gameplay release.

Do not relabel the base's emulator reports with the new ROM hash. Instead prove
that code and every byte outside the fixed title image are identical, and name
the original reports explicitly. Boot/frontend/loading run on the new ROM.
"""
import argparse,hashlib,json,os,re,struct,subprocess,sys,zlib
from pathlib import Path
from check_release_matrix import MATRIX,case_checker
ROOT=Path(__file__).resolve().parents[1]
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def read(p):return json.loads(p.read_text())
def constant(p,name):return int(re.search(r'^#define '+name+r' (\d+)UL$',p.read_text(),re.M)[1])
def main():
 p=argparse.ArgumentParser();p.add_argument('--candidate',type=Path,required=True);p.add_argument('--clean',type=Path,required=True);p.add_argument('--base',type=Path,required=True);a=p.parse_args()
 out,clean,base=(v.resolve() for v in (a.candidate,a.clean,a.base));assert len({out,clean,base})==3
 old=read(base/'verification.json');oldsha=digest(base/'UMK3.UZE');sha=digest(out/'UMK3.UZE')
 count=sum(map(len,MATRIX));assert old['passed'] and old['uze_sha256']==oldsha and old['gameplay_scenario_count']==count
 # Require the full direct-validation checkpoint, never another derivative.
 assert 'base_checkpoint' not in old and old['source_test_count']>=304
 evidence={}
 for name in [n+'-checks.json' for lane in MATRIX for n,_ in lane]:assert name in old['reports'],name
 for name in old['reports']:
  d=read(base/name);assert d['passed'] and d.get('uze_sha256',d.get('rom_sha256'))==oldsha,name
  evidence[name]=dict(sha256=digest(base/name),uze_sha256=oldsha)
 build,fresh,previous=(read(d/'build.json') for d in (out,clean,base))
 assert build['uze_sha256']==fresh['uze_sha256']==sha!=oldsha
 assert build['build_sources']==fresh['build_sources']
 changed={n for n in set(build['build_sources'])|set(previous['build_sources']) if build['build_sources'].get(n)!=previous['build_sources'].get(n)}
 logo='build/reference/umk3/assets/Ultimate MK3 Logo:Layered'
 assert changed=={'tools/psx_title.py','tools/build.py',logo},('Not a title-only source change',changed)
 for n,h in build['build_sources'].items():assert digest(ROOT/n)==h,('Build source changed',n)
 for name in ('MK.bin','MK.DAT','AUDIO.DAT','WORLD.DAT','front_assets.h','psx_assets.h','assets.h','gameinfo.properties'):
  assert (out/name).read_bytes()==(base/name).read_bytes(),('Gameplay/code/data changed',name)
  assert (clean/name).read_bytes()==(out/name).read_bytes(),('Clean build differs',name)
 front=(out/'FRONT.DAT').read_bytes();prior=(base/'FRONT.DAT').read_bytes()
 start=constant(out/'front_assets.h','MK_TITLE_PALETTE');pixels=constant(out/'front_assets.h','MK_TITLE_PIXELS');end=constant(out/'front_assets.h','MK_SELECT_PREVIEWS')
 assert pixels==start+16 and end==pixels+160*128//2 and len(front)==len(prior)
 assert front[:start]==prior[:start] and front[end:]==prior[end:] and front[start:end]!=prior[start:end]
 assert (clean/'FRONT.DAT').read_bytes()==front
 title=read(out/'title.json');assert title['hashes']['logo']==digest(ROOT/logo) and title['resolution']==[160,128]
 assert bytes(title['palette'])==front[start:pixels]
 uze=(out/'UMK3.UZE').read_bytes();prior_uze=(base/'UMK3.UZE').read_bytes();rom=(out/'MK.bin').read_bytes()
 payload=b''.join((out/n).read_bytes() for n in ('MK.DAT','FRONT.DAT','AUDIO.DAT','WORLD.DAT'))
 assert uze==(clean/'UMK3.UZE').read_bytes() and payload==(out/'UMK3.ALL').read_bytes()==(clean/'UMK3.ALL').read_bytes()
 assert uze[:61952]==prior_uze[:61952] and uze[:7]==b'UZEBOX\1' and len(rom)<=61440
 assert uze[512:512+len(rom)]==rom and uze[512+len(rom):61952]==b'\xff'*(61440-len(rom))
 assert uze[61952:]==payload and struct.unpack_from('<I',uze,334)[0]==zlib.crc32(rom)&0xffffffff
 assert struct.unpack_from('<I',uze,405)[0]==len(payload)
 assert 'dependency=UMK3.ALL' in (out/'gameinfo.properties').read_text() and 'BYTE sp[12]="UMK3    UZE"' in (out/'pff.c').read_text()
 reports={}
 for name in ('frontend','loading'):
  path=out/(name+'-checks.json');d=read(path)
  assert d['passed'] and d['uze_sha256']==sha and d['stack_guard_ok'] and d['stack_reserve_ok'] and d['stack_guard_bytes']==16,name
  if name=='frontend':
   scenario=d['release_scenario'];assert scenario['name']=='frontend' and scenario['options']==['--frontend-only']
   for n,h in scenario['checker_sources'].items():
    if case_checker(n,scenario['options']):assert digest(ROOT/n)==h,('Frontend checker changed',n)
  reports[path.name]=dict(sha256=digest(path),uze_sha256=sha)
 env={**os.environ,'UMK3_CHECK_ASSETS':str(out)}
 result=subprocess.run([sys.executable,'-m','unittest','discover','-s','tools','-p','test_*.py'],cwd=ROOT,env=env,capture_output=True,text=True)
 log=result.stdout+result.stderr;(out/'source-tests.log').write_text(log);assert result.returncode==0,'Source tests failed'
 tests=int(re.search(r'Ran (\d+) tests',log)[1])
 package=dict(passed=True,uze_sha256=sha,standalone_file='UMK3.UZE',file_bytes=len(uze),payload_bytes=len(payload),padding_bytes=61440-len(rom),clean_build_sha256=digest(clean/'UMK3.UZE'))
 (out/'package-checks.json').write_text(json.dumps(package,indent=2)+'\n')
 report=dict(passed=True,goal_complete=False,full_gameplay_parity=False,uze_sha256=sha,
  scope='Only the fixed-size title palette/image differs from the directly validated base ROM. Code, gameplay, sound and all other runtime bytes are identical. Fresh frontend/loading checks and source tests use this derivative ROM; base gameplay/AVR reports retain their original ROM hash.',
  base_checkpoint=dict(path=str(base/'verification.json'),sha256=digest(base/'verification.json'),uze_sha256=oldsha,reports=evidence),
  inherited_gameplay_scenario_count=count,fresh_scenarios=['frontend','loading'],reports=reports,source_test_count=tests,
  title_front_byte_range=[start,end],source_changes=sorted(changed),package='package-checks.json',
  flash_bytes=build['flash_bytes'],static_sram_bytes=build['static_sram_bytes'],stack_headroom_bytes=build['stack_headroom_bytes'],remaining=build['unfinished_gameplay'],physical_hardware_tested=False)
 (out/'verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
