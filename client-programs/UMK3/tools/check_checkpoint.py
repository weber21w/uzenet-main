"""Verify the robot-air checkpoint, including the isolated Cyrax Run fix.

This records a scoped development checkpoint, never full UMK3 parity. Reports
are explicitly selected and their ROM hashes checked; unrelated old reports
and duplicate nested case lists are not counted.
"""
import argparse,hashlib,json,re,struct,subprocess,sys,zlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser();parser.add_argument('--candidate',type=Path,required=True);parser.add_argument('--baseline',type=Path,required=True);parser.add_argument('--clean',type=Path,required=True)
args=parser.parse_args();out=args.candidate.resolve();base=args.baseline.resolve();clean=args.clean.resolve()
digest=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
uze=(out/'UMK3.UZE').read_bytes();rom=(out/'MK.bin').read_bytes();payload=(out/'UMK3.ALL').read_bytes();sha=digest(out/'UMK3.UZE');oldsha=digest(base/'UMK3.UZE')
assert digest(clean/'UMK3.UZE')==sha,'Clean build differs from the candidate'
assert uze[:7]==b'UZEBOX\1' and uze[512:512+len(rom)]==rom
assert uze[512+len(rom):61952]==b'\xff'*(61440-len(rom)) and uze[61952:]==payload
assert struct.unpack_from('<I',uze,334)[0]==zlib.crc32(rom)&0xffffffff
assert struct.unpack_from('<I',uze,405)[0]==len(payload)
assert 'dependency=UMK3.ALL' in (out/'gameinfo.properties').read_text()
assert 'BYTE sp[12]="UMK3    UZE"' in (out/'pff.c').read_text()
build=json.loads((out/'build.json').read_text());assert build['uze_sha256']==sha
for path,expected in build['build_sources'].items():assert digest(ROOT/path)==expected,('Tracked build source changed',path)
symbols={q[-1].split('.lto_priv.')[0]:int(q[0],16) for l in (out/'MK.sym').read_text().splitlines() if len(q:=l.split()) in (3,4)}
old=(base/'MK.bin').read_bytes();changed=[i for i,(a,b) in enumerate(zip(old,rom)) if a!=b]
rate=symbols['fighter_traits']+3*11+5
assert len(old)==len(rom) and changed==[rate] and (old[rate],rom[rate])==(3,6),'The inherited test scope requires exactly the Cyrax Run-rate data patch'
assert (base/'UMK3.ALL').read_bytes()==payload


def report(directory,name,expected):
    r=json.loads((directory/name).read_text());assert r['passed'] is True and r['uze_sha256']==expected,(name,'report is failed or stale')
    return r


gameplay={};count=0
for name in ('run-checks.json','controls-idle-checks.json'):
    r=report(out,name,sha);n=len(r.get('native',r.get('feature'))['cases']);count+=n
    gameplay[name]=dict(passed=True,matches_current_rom=True,cases=n)
for name in ('core-checks.json','robot-air-checks.json','rounds-checks.json'):
    r=report(base,name,oldsha)
    n=len(r['native']['cases']) if name=='core-checks.json' else len(r['feature']['cases']) if name=='robot-air-checks.json' else len(r['rounds']['cases'])+len(r['music_loops']['cases'])
    count+=n;gameplay[str(base.relative_to(ROOT)/name)]=dict(passed=True,uze_sha256=oldsha,cases=n,
        inherited_via='run-rate-difference-checks.json: all other ROM bytes and all assets identical; Cyrax Run is covered by the new eight-fighter Run suite')
models={};model_count=0
for name,fields in (('height-selection-avr-checks.json',('reaction_cases','block_return_cases')),('cyrax-rules-avr-checks.json',('command_cases',)),('coordinate-avr-checks.json',('x_cases','y_cases')),('ground-cache-avr-checks.json',('cases',)),('flying-distance-avr-checks.json',('flying_distance_cases',)),('picture-abi-avr-checks.json',('cases',)),('button-clock-avr-checks.json',('irq_cases',))):
    r=report(base,name,oldsha);n=sum(r[f] for f in fields);model_count+=n
    models[name]=dict(passed=True,uze_sha256=oldsha,cases=n,inherited_via='run-rate-difference-checks.json; these model cases do not read the Cyrax Run-rate field')
guard=json.loads((out/'fixed-asm-checks.json').read_text());assert guard['uze_sha256']==sha
run=subprocess.run([sys.executable,'-m','unittest','discover','-s','tools','-p','test_*.py'],cwd=ROOT,capture_output=True,text=True)
log=run.stdout+run.stderr;(out/'source-tests.log').write_text(log);assert run.returncode==0,'Source tests failed'
tested=re.search(r'Ran (\d+) tests',log);assert tested
package=dict(passed=True,uze_sha256=sha,standalone_file='UMK3.UZE',payload_bytes=len(payload),padding_bytes=61440-len(rom),clean_build_sha256=digest(clean/'UMK3.UZE'),code_crc32=hex(zlib.crc32(rom)&0xffffffff))
(out/'package-checks.json').write_text(json.dumps(package,indent=2)+'\n')
r=dict(passed=True,goal_complete=False,full_gameplay_parity=False,uze_sha256=sha,
    scope='Eight-fighter core combat, native robot air slams/pursuit, corrected short/tall classification, Run/idle/controller behavior, victories/music and linked AVR arithmetic/input clocks',
    gameplay_cases=count,gameplay=gameplay,avr_model_cases=model_count,avr_models=models,
    source_test_count=int(tested[1]),source_test_log='source-tests.log',package='package-checks.json',
    source_reproducibility='Fresh full export/build is byte-identical; build.json records tracked runtime/exporter source hashes',
    remaining=build['unfinished_gameplay'],physical_hardware_tested=False)
(out/'verification.json').write_text(json.dumps(r,indent=2)+'\n')
print(dict(passed=True,goal_complete=False,uze_sha256=sha,gameplay_cases=count,avr_model_cases=model_count,source_tests=int(tested[1])))
