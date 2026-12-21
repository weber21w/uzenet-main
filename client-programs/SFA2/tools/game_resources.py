"""Explicit, capture-independent inputs for game asset builds."""
import os
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
RESOURCES = ROOT/'assets/resources'

def image(name):
    with Image.open(RESOURCES/'graphics'/name) as source:
        return source.copy()

def output_dir():
    return Path(os.environ.get('SFA2_OUTPUT', str(ROOT/'build/audio-fifo'))).resolve()

def movie_dir():
    return output_dir()/'fmv' if os.environ.get('SFA2_OUTPUT') else ROOT/'build/fmv'
