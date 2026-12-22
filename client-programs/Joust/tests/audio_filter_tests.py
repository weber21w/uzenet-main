"""Guard against scoring a filtered signal against itself or rewarding silence."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import numpy as np
from optimize_adpcm_filters import spectrum, compare
t=np.arange(4096)/15180
def pcm(x):return np.clip(np.rint(128+x),0,255).astype(np.uint8).tobytes()
low=35*np.sin(2*np.pi*500*t); high=35*np.sin(2*np.pi*5500*t)
original=pcm(low+high); ref=spectrum(original)
assert compare(ref,original)['loss']==0
assert compare(ref,original)['grade']==100
assert compare(ref,pcm(low))['loss']>0.1, 'Deleted treble must count as error'
assert compare(ref,bytes([128])*len(t))['loss']>compare(ref,pcm(low))['loss']
assert compare(spectrum(bytes([128])*len(t)),bytes([128])*len(t))['loss']==0
print('Filter score: identity, silence, deleted treble and finite silence reference pass')
