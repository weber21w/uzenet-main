"""Canonical production SPI ranges shared with the full-color AVR sources."""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
HEADER = ROOT / 'experiments/full-color/spi-layout.h'
VALUES = {name: int(value) for name, value in re.findall(
    r'^#define (FC_\w+)\s+(\d+)\s*$', HEADER.read_text(), re.M)}
RANGES = {name: (VALUES[f'FC_{key}_BASE'], VALUES[f'FC_{key}_BYTES'])
          for name, key in (('atlas', 'ATLAS'), ('backgrounds', 'BACKGROUNDS'), ('terrain_lookup','TERRAIN_LOOKUP'),
                            ('resident_table','RESIDENT_TABLE'),('catalog_tiles','CATALOG_TILES'),
                            ('monster_commands','MONSTER_COMMAND'),('camera_packet', 'CAMERA_PACKET'),
                            ('aligned_commands', 'JOB_STREAM'), ('piece_command', 'PIECE_COMMAND'))}
RANGES['scene'] = (VALUES['FC_WORLD_GRID_BASE'], VALUES['FC_WORLD_SCENE_BYTES'])


def build_profile():
    """Separate hardware version, never an automatic 128K art fallback."""
    return dict(id='gauntlet-full-color-256k',title='Gauntlet Full Color (256K)',
        required_spi_bytes=VALUES['FC_SPI_BYTES'],required_spi_banks=VALUES['FC_SPI_BYTES']//65536,
        output_directory='build/full-color-256k',
        stage='Assets and renderer components; all-level playable firmware pending')


def describe():
    ordered = sorted(RANGES.items(), key=lambda item: item[1][0])
    end = 131072
    for name, (base, size) in ordered:
        assert base >= end and size > 0, (name, base, size, end)
        end = base + size
    assert end <= VALUES['FC_SPI_BYTES']
    return {name: dict(base=base, bytes=size, end=base+size)
            for name, (base, size) in ordered}


describe()
