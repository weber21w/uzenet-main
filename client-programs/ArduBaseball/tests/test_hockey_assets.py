from pathlib import Path
import sys
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from generate_colour_assets import parse
art=parse(ROOT/'Uzebox/Generated/ColourAssets.inc.h')
assert len(art['bgTileMap'])==40*16
assert max(art['bgTileMap'])*8<len(art['bgTiles'])
for name in ('upperGoalSprite','upperGoalSpriteMask','lowerGoalSprite','lowerGoalSpriteMask'):
 assert len(art[name])==32*26//8
assert len(art['playerCrop'])==25*6
print('PASS hockey assets: 320x128 horizontal rink, transposed goals, all 25 upright skater frames')
