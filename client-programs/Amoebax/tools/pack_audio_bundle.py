"""Append resident audio after the unchanged AXSD background container."""
from pathlib import Path
root = Path(__file__).resolve().parents[1] / 'data'
background = (root / 'amoebax_sd.bin').read_bytes()
audio = (root / 'amoebax_audio.bin').read_bytes()
padding=bytes(-len(background)%512)
(root / 'amoebax_adpcm_bundle.bin').write_bytes(background + padding + audio)
print('Bundled %d background bytes + %d audio bytes' % (len(background), len(audio)))
