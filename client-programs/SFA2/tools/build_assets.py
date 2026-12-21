"""Generate graphics/audio/gameplay assets from assets/resources and source audio.

Requires Python with NumPy/Pillow, ffmpeg, and a host C compiler (gcc).
No emulator, savestate, raw capture or pre-existing exported bank is required.
SFA2_OUTPUT may select an isolated output directory for validation.
"""
import hashlib,json
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]

def main():
    resources=ROOT/'assets/resources'
    manifest=json.loads((resources/'manifest.json').read_text())
    rom=ROOT/'assets/Street Fighter Alpha 2 (USA).sfc'
    if hashlib.sha256(rom.read_bytes()).hexdigest()!=manifest['source_rom_sha256']:
        raise SystemExit('The source ROM does not match the recovered resource set.')
    for name,entry in manifest['files'].items():
        path=resources/name
        if not path.is_file() or hashlib.sha256(path.read_bytes()).hexdigest()!=entry['sha256']:
            raise SystemExit(f'Missing or changed resource: {path}')
    source=ROOT/'tools/build_fifo.py'
    text=source.read_text()
    # Share the same complete asset pipeline with the combined developer build;
    # leave firmware compilation/PackRom to relink_fifo.py and build_default.py.
    exec(compile(text[:text.index('def tool(')],str(source),'exec'),
         dict(__file__=str(source),__name__='__main__'))
    print('Game assets rebuilt from explicit resources and FLAC/WAV audio.')

if __name__=='__main__':main()
