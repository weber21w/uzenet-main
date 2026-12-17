from pathlib import Path
import sys
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from generate_colour_assets import parse
art=parse(ROOT/'Uzebox/Generated/ColourAssets.inc.h')
assert len(art['bgTileMap'])==32*32
assert max(art['bgTileMap'])*8<len(art['bgTiles'])
assert len(art['playerCrop'])==12*6
print('PASS baseball assets: 256x256 diamond and 12 upright player poses')
