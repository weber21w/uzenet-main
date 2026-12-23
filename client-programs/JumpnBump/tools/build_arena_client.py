"""Explicitly import native AVR assembly for the arena transport reference.

Normal production builds assemble the maintained output and never run a C
frontend. This command deliberately regenerates only the selected output.
"""
from pathlib import Path
import argparse,hashlib,json,re,shlex,subprocess,tempfile
root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--output',required=True,type=Path);args=p.parse_args()
cmd=subprocess.check_output(['make','-C',str(root/'default'),'-Bn','JNB_ALL_ASM=0','JnbUzeNet.o'],text=True)
flags=next(shlex.split(l) for l in cmd.splitlines() if '/avr-gcc ' in l and '../JnbUzeNet.c' in l)
flags=[a for a in flags if a not in ('-flto','-c','-gdwarf-2') and not a.startswith('-DJNB_ALL_ASM=')]
flags+=['-DJNB_ALL_ASM=1','-S']
with tempfile.TemporaryDirectory(prefix='jnb-arena-import-') as tmp:
    raw=Path(tmp)/'client.s';flags[flags.index('-o')+1]=str(raw)
    subprocess.run(flags,cwd=root/'default',check=True)
    source=raw.read_text();assert '.gnu.lto_' not in source
rows=[];debug=False
for line in source.splitlines():
    if re.match(r'\s*\.section\s+',line):debug=bool(re.match(r'\s*\.section\s+\.debug',line))
    elif re.match(r'\s*\.(text|data|bss)\b',line):debug=False
    if debug or re.match(r'\s*\.(file|loc|cfi_\w+|ident)\b',line):continue
    rows.append(line)
local_funcs={m.group(1) for line in rows if (m:=re.match(r'^\s*\.type\s+([A-Za-z0-9_.]+),\s*@function\b',line))}
rows=[re.sub(r'^(\s*)(call|jmp)(\s+)([A-Za-z0-9_.]+)\s*$',lambda m: f'{m.group(1)}r{m.group(2)}{m.group(3)}{m.group(4)}' if m.group(4) in local_funcs else m.group(0),line) for line in rows]
args.output.write_text('/* Native arena transport, compiled from JnbUzeNet.c with AVR GCC 7.3.0.\n * Maintained production assembly; no LTO or runtime C frontend. */\n'+'\n'.join(rows)+'\n')
record={'compiler':subprocess.check_output([flags[0],'--version'],text=True).splitlines()[0],
        'reference_sha256':hashlib.sha256((root/'JnbUzeNet.c').read_bytes()).hexdigest(),
        'native_sha256':hashlib.sha256(args.output.read_bytes()).hexdigest()}
(root/'assembly/ARENA_NET.json').write_text(json.dumps(record,indent=2)+'\n')
