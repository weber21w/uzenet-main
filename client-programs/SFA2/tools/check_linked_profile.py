"""Check linked compatibility bytes, typed-main validation and no-mask profile."""
import argparse,hashlib,json,re,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--build',type=Path,required=True);O=p.parse_args().build.resolve();sys.path.insert(0,str(R/'tools'))
from network_identity import identity
code=(O/'SFA2-walk.bin').read_bytes();sha=hashlib.sha256(code).hexdigest();signature=identity(R,(O/'SFA2.DAT').read_bytes(),full_roster='0',height=128)
sym={v[-1]:int(v[0],16)&65535 for l in(O/'SFA2-walk.sym').read_text().splitlines()if len(v:=l.split())in(3,4)}
header=bytes(map(int,re.search(r'SFA2_NET_COMPAT_BYTES ([\d,]+)',(O/'network_compat.h').read_text())[1].split(',')))
assert signature==header==code[sym['network_config']+11:sym['network_config']+15]
assert not re.search(r'\bcli\b',(O/'SFA2-walk.lss').read_text())
j=dict(passed=True,compatibility=list(signature),source_and_payload_identity_exact=True,linked_config_exact=True,interrupts_never_masked=True,code_sha256=sha)
(O/'compatibility-checks.json').write_text(json.dumps(j,indent=2)+'\n')
manifest=json.loads((O/'build-sources.json').read_text());assert not any(x['path'].endswith('/main.c')for x in manifest['inputs'])
assert any(x['path'].endswith('/main.c')for x in manifest['compile_only_C_checks'])
files=['main.c','main_abi.h','presentation_abi.h','scene_abi.h','fat_abi.h','game.h','network.h','input_queue.h']
j=dict(passed=True,syntax_only=True,linked_C_main=False,headers_sha256={'fifo_display/'+f:hashlib.sha256((R/'fifo_display'/f).read_bytes()).hexdigest()for f in files},code_sha256=sha)
(O/'main-abi-checks.json').write_text(json.dumps(j,indent=2)+'\n');print('Linked profile, compatibility, main ABI and CLI checks passed')
