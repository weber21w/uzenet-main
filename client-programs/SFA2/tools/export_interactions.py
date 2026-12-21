"""Pack recovered throw/dizzy/command-grab resources without emulator traces."""
from pathlib import Path
import shutil
from game_resources import RESOURCES
R=Path(__file__).resolve().parents[1]

def generate(out,address):
    from throw_voices import apply as throw_voices
    blob=throw_voices((RESOURCES/'combat/interactions.bin').read_bytes())
    defines=(RESOURCES/'combat/interactions-defines.h').read_text()
    (out/'interaction_assets.h').write_text(f'#define INTERACTION_OFFSET {address}UL\n'+defines)
    (R/'fifo_display/interaction_data.h').write_text('#ifndef __AVR__\n'+defines+'static const uint8_t interaction_data[]={'+','.join(map(str,blob))+'};\n#endif\n')
    for name in ('interaction-source.json','command-grab-source.json'):
        shutil.copy2(RESOURCES/'combat'/name,out/name)
    return blob
