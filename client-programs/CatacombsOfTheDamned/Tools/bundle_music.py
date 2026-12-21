"""Create a sector-based music dependency for PackRom to append to the UZE."""
import sys
from pathlib import Path
from music_inc_metadata import parse_bytes

if __name__ == '__main__':
    if sys.argv[1] == '--data':
        music = bytes(parse_bytes(Path(sys.argv[2])))
        data = (1).to_bytes(4, 'little').ljust(512, b'\0')
        data += music.ljust((len(music) + 511) // 512 * 512, b'\0')
        Path(sys.argv[3]).write_bytes(data)
        sys.exit(0)
    raise SystemExit('Usage: bundle_music.py --data music.inc music.dat')
