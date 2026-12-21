"""Experimental full-color scene and atlas in the existing single-file UZE.

No changes to the normal eleven-asset catalog or its published bundle.
"""
import struct
from level_compression import crc16
from uze_assets import ASSETS, FIRST_SECTOR
from full_color_spi_layout import VALUES as SPI_LAYOUT

SCENE_NAME = 'FCLEVEL.DAT'
ART_NAME = 'FCART.DAT'
SCENE_BYTES = 64 * 60 + 16


def scene_record(payload,version=4,recolor=False,texture=False):
    assert version in (4,6)
    maximum=SCENE_BYTES+SPI_LAYOUT['FC_BACKGROUNDS_BYTES']+SPI_LAYOUT['FC_JOB_STREAM_BYTES']+SPI_LAYOUT['FC_TERRAIN_LOOKUP_BYTES']
    if version==6:maximum+=SPI_LAYOUT['FC_MONSTER_COMMAND_BYTES']
    assert SCENE_BYTES < len(payload) <= maximum
    assert not(recolor and texture) and (not(recolor or texture) or version==6)
    magic=b'FCT6' if texture else b'FCR6' if recolor else f'FCM{version}'.encode('ascii')
    return magic + struct.pack('<HH', len(payload), crc16(payload)) + payload


def art_record(atlas):
    assert len(atlas)==SPI_LAYOUT['FC_ATLAS_BYTES']
    return b'FCA1'+struct.pack('<IH',len(atlas),crc16(atlas))+atlas


def fixture_payloads(folder):
    """Scene segments emitted by the same compositor used by frame checks."""
    from pathlib import Path
    folder=Path(folder)
    world=(folder/'level9-map-fixture.dat').read_bytes()
    backgrounds=(folder/'level9-backgrounds-fixture.dat').read_bytes()
    commands=(folder/'level9-overlays-fixture.dat').read_bytes()
    lookup=(folder/'level9-terrain-lookup-fixture.dat').read_bytes()
    assert len(world)==SCENE_BYTES and len(backgrounds)%32==0
    assert len(lookup)==SPI_LAYOUT['FC_TERRAIN_LOOKUP_BYTES']
    return world,backgrounds,commands,lookup


def append_scene(image, record):
    return append_asset(image,record,len(ASSETS)+1,SCENE_NAME)


def append_art(image,record):
    return append_asset(image,record,len(ASSETS)+2,ART_NAME)


def append_asset(image,record,index,name):
    """Use a spare directory entry; preserve all existing asset sectors."""
    image = bytearray(image)
    directory = FIRST_SECTOR * 512
    entry = directory + index * 32
    assert image[directory:directory + 4] == b'GAF2'
    assert entry + 64 <= directory + 512, 'Experimental directory needs another sector'
    assert image[entry:entry + 32] == bytes(32), 'Asset slot is already occupied'
    assert len(image) % 512 == 0
    assert len(image) == directory + struct.unpack_from('<I', image, 405)[0]
    assert len(name)<13
    image[entry:entry + len(name)] = name.encode('ascii')
    struct.pack_into('<II', image, entry + 16, len(record), len(image) // 512)
    image += record + bytes((-len(record)) % 512)
    struct.pack_into('<I', image, 405, len(image) - directory)
    return bytes(image)
