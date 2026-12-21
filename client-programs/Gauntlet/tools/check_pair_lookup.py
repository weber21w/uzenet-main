"""All codec inputs and guarded sprite rows versus the arithmetic assembly."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/pair-lookup';out.mkdir(exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
def section(source,name):
    a=source.index('.section .text.'+name+',');b=source.find('.section ',a+1)
    return source[a:b if b>=0 else len(source)]
source=(root/'video-init.S').read_text()
names=['ComposeHeroRow','ComposeHeroRows','PairEncode','PairEncodeR22']
(out/'kernel.S').write_text(''.join(section(source,n) for n in names))
elf=base+'/build/pair-lookup/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g',
 '-DGAUNTLET_TAS_COMPAT=0','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/pair_lookup_test.c',base+'/tests/reference/pair_composition.S',
 base+'/build/pair-lookup/kernel.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu\\n", (unsigned char)passed, (unsigned short)failure, (unsigned long)cases'],
 text=True,capture_output=True,timeout=90)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 16640\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,codec_inputs=256,composed_rows=16384,
            fine_x_offsets=8,flash_values=[0,128,133,255],pair_counts=[4,8],
            skipped_slots=[254,255],unaligned_destination=True,guards=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
