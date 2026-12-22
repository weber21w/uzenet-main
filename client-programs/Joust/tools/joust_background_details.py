"""Offline shading atlas; preserves every original object opacity bit."""
from pathlib import Path
from functools import lru_cache
import json
@lru_cache(maxsize=1)
def atlas():
    pixels=json.loads((Path(__file__).resolve().parents[1]/'assets/joust_background_details.json').read_text())['pixels']
    return {(x,y):(old,new) for x,y,old,new in pixels}
def shade_pixel(x,y,color):
    pair=atlas().get((x,y))
    return pair[1] if pair and color==pair[0] else color
