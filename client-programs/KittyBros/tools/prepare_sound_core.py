"""Build the kernel wrapper with KittyBros's frozen, tested inline mixer."""
import argparse
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('kernel_core', type=Path)
parser.add_argument('output', type=Path)
args = parser.parse_args()
source = args.kernel_core.read_text()
needle = '#include "soundMixerInline.s"'
if source.count(needle) != 1:
    raise SystemExit('Kernel inline-mixer include changed; review the wrapper before building')
mixer = (ROOT / 'kitty_mode13/soundMixerInline.s').read_bytes().replace(b'\r\n', b'\n')
provenance = json.loads((ROOT / 'kitty_mode13/SOUND_SOURCE.json').read_text())
if hashlib.sha256(mixer).hexdigest() != provenance['sha256']:
    raise SystemExit('Frozen inline mixer differs from SOUND_SOURCE.json')
args.output.parent.mkdir(parents=True, exist_ok=True)
args.output.write_bytes(source.replace(needle, '#include "kitty_sound_mixer.s"').encode())
(args.output.parent / 'kitty_sound_mixer.s').write_bytes(mixer)
