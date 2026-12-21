"""Derive AVR field offsets from the real VS header for debugger fixtures."""
from pathlib import Path
import os,struct,subprocess
ROOT=Path(__file__).resolve().parents[1]
def layout(out):
    fields=['phase','stage','round','seconds','frame','round_ticks','under','held','charge','hurt',
            'muddy.x','muddy.y','muddy.dir','muddy.stun','muddy.cooldown',
            'jinbe.x','jinbe.y','jinbe.dir','jinbe.cooldown','jinbe.stun',
            'hoe_state','hoe_tick','hoe_x','hoe_y','maggie_tick','maggie']
    expr=','.join(f'offsetof(MoleVs,{n}),sizeof(((MoleVs*)0)->{n})' for n in fields)
    src=out/'vs-layout.c';obj=src.with_suffix('.o');binary=src.with_suffix('.bin')
    src.write_text('#include <stddef.h>\n#include "vs_game.h"\nconst unsigned short layout[]={'+expr+'};\n')
    def compiler_path(path):
        if os.name!='nt':return str(path)
        path=path.resolve()
        return '/mnt/'+path.drive[0].lower()+path.as_posix()[2:]
    prefix=['wsl','-e'] if os.name=='nt' else []
    subprocess.run(prefix+['avr-gcc','-mmcu=atmega644','-Os','-I'+compiler_path(ROOT),'-c',compiler_path(src),'-o',compiler_path(obj)],check=True)
    subprocess.run(prefix+['avr-objcopy','-O','binary','-j','.rodata',compiler_path(obj),compiler_path(binary)],check=True)
    values=struct.unpack('<'+'H'*len(fields)*2,binary.read_bytes())
    return {n:values[i*2:i*2+2] for i,n in enumerate(fields)}
