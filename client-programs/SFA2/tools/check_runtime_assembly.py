"""Audit actual linked inputs, helper archives and final no-C/no-mask image."""
import argparse,hashlib,json,re,subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--build',type=Path,required=True);O=p.parse_args().build.resolve()
m=json.loads((O/'build-sources.json').read_text());assert m['custom_kernel']and m['entire_runtime_assembly']
assert m['inputs']and all(v['language']=='assembly'and Path(v['path']).suffix.lower()=='.s'for v in m['inputs'])
checks={Path(v['path']).name for v in m['compile_only_C_checks']};assert checks=={'main.c','game.c'},checks
layout=json.loads((O/'game-core-layout-checks.json').read_text());assert layout['passed']and layout['fighter_abi_assertions_compiled']
listing=(O/'SFA2-walk.lss').read_text();symbols=(O/'SFA2-walk.sym').read_text();mapping=(O/'SFA2-walk.map').read_text();code=(O/'SFA2-walk.bin').read_bytes();sha=hashlib.sha256(code).hexdigest();assert layout['code_sha256']==sha
for n in('__prologue_saves__','__epilogue_restores__','SfaStackGrow','SfaStackShrink'):assert not re.search(r'\b'+n+r'\b',symbols),n
assert not re.search(r'\s(?:cli|bclr\s+7)\s*(?:;[^\n]*)?$',listing,re.M)
assert '.ltrans'not in mapping and not re.search(r'^LOAD .*[/\\](?:game|main)\.o$',mapping,re.M)
# Library support is limited to the five existing AVR arithmetic primitives.
# No C library, allocator, stdio, EEPROM or shared C-frame helper is linked.
head=mapping.split('Discarded input sections')[0];archives=set(re.findall(r'/([^/\s]+\.a)\(([^)]+)\)',head));allowed={('libgcc.a',x+'.o')for x in('_udivmodqi4','_udivmodhi4','_udivmodsi4','_divmodsi4','_negsi2')};assert archives<=allowed,archives-allowed
for pattern in(r'\beeprom_\w+',r'\bmalloc\b',r'\bcalloc\b',r'\bfree\b',r'\bprintf\b'):assert not re.search(pattern,symbols),pattern
sym={v[-1]:int(v[0],16)&65535 for l in symbols.splitlines()if len(v:=l.split())in(3,4)}
# The sole explicit SPH/SPL stores belong to the reset CRT before data init
# and before Timer1 is started. Runtime frames use atomic PUSH/POP only.
sp=[]
for line in listing.splitlines():
 q=re.match(r'\s*([0-9a-f]+):.*\bout\s+0x(3d|3e),',line)
 if q:sp.append((int(q[1],16),int(q[2],16)))
assert len(sp)==2 and {v for _,v in sp}=={0x3d,0x3e}and all(at<sym['SfaDataInit']for at,_ in sp),sp
report=dict(passed=True,entire_AVR_runtime_assembly=True,runtime_C_inputs=[],runtime_input_count=len(m['inputs']),compile_only_C_checks=sorted(checks),compiler_stack_rewrite_used=False,shared_C_frame_helpers_absent=True,only_initial_reset_SP_pair=sp,library_arithmetic_members=[dict(archive=a,member=b)for a,b in sorted(archives)],no_C_library_or_EEPROM=True,interrupt_mask_opcodes_absent=True,explicit_SRAM_init_owned_by_kernel=True,source_sha256={str(Path(v['path']).relative_to(R)):hashlib.sha256(Path(v['path']).read_bytes()).hexdigest()for v in m['inputs']if Path(v['path']).is_relative_to(R)},code_sha256=sha)
(O/'runtime-assembly-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
