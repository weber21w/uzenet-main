"""Cold palette expansion tables; pixel-time encoders stay in flash."""
import json,re
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
    bg=json.loads((ROOT/'tools/codec.json').read_text())['s240_bg_sequence']
    text=(ROOT/'player_codec.h').read_text()
    pair=list(map(int,re.search(r'pair_sequence\[257\].*?\{([^}]+)',text).group(1).split(',')))
    assert len(bg)==256 and len(pair)==257 and pair[-1]==0
    from sfx_storage import streams,gui_cues
    (ROOT/'default/GUI.DAT').write_bytes(bytes(bg+pair+[v for row in json.loads((ROOT/'tools/hud_font.json').read_text()) for v in row])+streams()[0x16]+gui_cues())
if __name__=='__main__':main()
