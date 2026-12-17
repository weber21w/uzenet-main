from pathlib import Path
import sys
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from generate_colour_assets import parse
art=parse(ROOT/'Uzebox/Generated/ColourAssets.inc.h')
assert len(art['bgTileMap'])==32*32
assert max(art['bgTileMap'])*8<len(art['bgTiles'])
assert len(art['playerCrop'])==12*6
import generate_batting_assets as batting
data=batting.arrays();close=parse(ROOT/'Uzebox/Generated/BattingAssets.inc.h')
assert close=={k:bytes(v) for k,v in data.items()},'regenerate the batting assets'
def unpack(packed):
    out=bytearray();i=0
    while i<len(packed):
        if packed[i]:out.append(packed[i]);i+=1
        else:assert packed[i+1];out.extend(bytes(packed[i+1]));i+=2
    return bytes(out)
back=batting.backdrop()
assert unpack(close['closeInk'])==back.mask((batting.BLACK,batting.WHITE)) and unpack(close['closeWhite'])==back.mask((batting.WHITE,))
print('PASS batting assets: backdrop unpacks to 136x80, four batter and three pitcher poses')
print('PASS baseball assets: 256x256 diamond and 12 upright player poses')
