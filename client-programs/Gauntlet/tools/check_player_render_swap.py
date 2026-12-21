"""Exercise every byte value in the renderer-only context swap on AVR."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/render-overrun'
out.mkdir(exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
source=(root/'foreground.S').read_text();start=source.index('.section .text.PlayerRenderSwap,')
end=source.find('.section ',start+1)
(out/'swap.S').write_text(source[start:end if end>=0 else len(source)])
elf=base+'/build/render-overrun/swap-test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g',
    base+'/tests/player_render_swap_test.c',base+'/build/render-overrun/swap.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
    '-ex','break test_done','-ex','run','-ex',
    'printf "RESULT %u %u %lu\\n", (unsigned char)passed, (unsigned short)failure, (unsigned long)cases'],
    text=True,capture_output=True,timeout=120)
(out/'swap-test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 65536\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=65536,render_fields_match_full_context=True,
    other_fields_unchanged=True,double_swap_restores_both_contexts=True,execution='AVR instructions')
(out/'swap-test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
