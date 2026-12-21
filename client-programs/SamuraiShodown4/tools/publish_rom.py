"""Keep the latest successfully built ROM and companion assets in default/."""
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

def publish(rom, assets=()):
    rom = Path(rom)
    files = [(Path(p), Path(p).name) for p in assets] + [(rom, 'SFA2.uze')]
    for source, _ in files:
        if not source.is_file():
            raise FileNotFoundError(source)
    destination = ROOT / 'default'
    destination.mkdir(parents=True, exist_ok=True)
    for source, name in files:
        target = destination / name
        shutil.copy2(source, target)
        if target.read_bytes() != source.read_bytes():
            raise RuntimeError(f'Published file differs: {target}')
    print(f'Current ROM: {destination / "SFA2.uze"}')

if __name__ == '__main__':
    publish(sys.argv[1], sys.argv[2:])
