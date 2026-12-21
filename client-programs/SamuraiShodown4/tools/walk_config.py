"""Shared dimensions for the original demo and the shorter raster trial.

Set SFA2_HEIGHT=128 for the trial; the default remains the 192-line baseline.
"""
import os,json
from pathlib import Path

HEIGHT = int(os.environ.get('SFA2_HEIGHT', '192'))
if HEIGHT not in (128, 192):
    raise ValueError('Supported SFA2_HEIGHT values: 128, 192')
ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build' / ('audio-fifo' if os.environ.get('SFA2_FIFO')=='1' else 'audio' if os.environ.get('SFA2_AUDIO')=='1' else ('walk' if HEIGHT == 192 else f'walk{HEIGHT}'))
if os.environ.get('SFA2_OUTPUT'):OUT=Path(os.environ['SFA2_OUTPUT']).resolve()
TOP = 48 * HEIGHT // 192
if os.environ.get('SFA2_FIFO')=='1':TOP=16
STAGE = json.loads((ROOT/'stage_config.json').read_text()) if os.environ.get('SFA2_FIFO')=='1' else None
BOTTOM = HEIGHT if STAGE and STAGE['remove_bottom_hud'] else round(178 * HEIGHT / 192)
if STAGE:
    assert TOP <= STAGE['floor_start_line'] < HEIGHT-1
    assert 0 < STAGE['upper_scroll_scale_q7'] <= STAGE['bottom_scroll_scale_q7'] <= 128

def scroll_rate(y):
    if not STAGE:return 128
    top=STAGE['floor_start_line'];near=STAGE['bottom_scroll_scale_q7'];far=STAGE['upper_scroll_scale_q7']
    return far if y<=top else far+(near-far)*(y-top)//(HEIGHT-1-top)

def row_camera(camera,y):
    rate=scroll_rate(y)
    offset=(camera-120)*rate
    return 120+(-1 if offset<0 else 1)*((abs(offset)+128)//256)*2

FEET = round(169 * HEIGHT / 192)
SPRITE_HEIGHT = (88 * HEIGHT + 191) // 192
FIRST_LINE = 36 + (192 - HEIGHT) // 2
