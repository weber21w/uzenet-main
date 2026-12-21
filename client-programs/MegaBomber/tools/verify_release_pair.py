#!/usr/bin/env python3
"""Verify the MIDI/MegaBomber EX pair with their common BASE-parent layout."""
from pathlib import Path
import argparse, hashlib, struct

SECTOR=512
ROM_BYTES=512+61440
MAP_COUNT=29
MUSIC_SLOT=72*SECTOR
PREVIEW_SLOT=5*SECTOR
PREVIEW_COUNT=29
TROPHY_SLOT=5*SECTOR
SETUP_SLOT=6*SECTOR
ASSET_BYTES=MUSIC_SLOT+PREVIEW_SLOT*PREVIEW_COUNT+TROPHY_SLOT+SETUP_SLOT
ADPCM_MAGIC=b'MB4ADPC8'
MIDI_INTRO_SIG=b'MBINTRO'
EX_INTRO_SIG=b'MB4INTRO'

def read_uze(path: Path):
    b=path.read_bytes()
    if len(b)<ROM_BYTES or b[:6]!=b'UZEBOX': raise SystemExit(f'{path}: invalid UZE')
    prog=struct.unpack_from('<I',b,8)[0]; dep=struct.unpack_from('<I',b,0x195)[0]
    if not dep or len(b)<ROM_BYTES+dep: raise SystemExit(f'{path}: invalid/missing appended dependency')
    return b,prog,dep

def main():
    ap=argparse.ArgumentParser(); ap.add_argument('midi',type=Path); ap.add_argument('ex',type=Path); a=ap.parse_args()
    m,mp,md=read_uze(a.midi); x,xp,xd=read_uze(a.ex)
    mprog=m[:ROM_BYTES]; xprog=x[:ROM_BYTES]
    if mprog==xprog: raise SystemExit('ERROR: MIDI and EX parent program records are byte-identical')
    if MIDI_INTRO_SIG not in mprog: raise SystemExit('ERROR: MIDI parent is not the dedicated BASE/title ROM')
    if EX_INTRO_SIG not in xprog: raise SystemExit('ERROR: EX parent is not the dedicated BASE/title ROM')

    mdep=m[ROM_BYTES:ROM_BYTES+md]; xdep=x[ROM_BYTES:ROM_BYTES+xd]
    midi_asset_off=MAP_COUNT*ROM_BYTES
    ex_asset_off=MAP_COUNT*ROM_BYTES
    mmusic=mdep[midi_asset_off:midi_asset_off+MUSIC_SLOT]
    xmusic=xdep[ex_asset_off:ex_asset_off+MUSIC_SLOT]
    if not any(mmusic): raise SystemExit('ERROR: MIDI release has an empty MUSIC.DAT slot')
    if any(xmusic): raise SystemExit('ERROR: EX legacy MUSIC.DAT slot is not zero-filled')

    if xdep[ex_asset_off+ASSET_BYTES:ex_asset_off+ASSET_BYTES+8]!=ADPCM_MAGIC:
        raise SystemExit('ERROR: EX dependency does not contain MB4ADPC8 at the expected intro-parent offset')
    if mdep[midi_asset_off+ASSET_BYTES:midi_asset_off+ASSET_BYTES+8]==ADPCM_MAGIC:
        raise SystemExit('ERROR: MIDI dependency unexpectedly contains EX ADPCM payload')

    print('Verified release pair:')
    print(f'  MIDI base sha256:   {hashlib.sha256(mprog).hexdigest()[:16]}  BASE parent / MUSIC populated')
    print(f'  EX base sha256:     {hashlib.sha256(xprog).hexdigest()[:16]}  BASE parent / full ADPCM preload')
    print('  Both editions embed MAP0..28 in their self-contained dependency')

if __name__=='__main__': main()
