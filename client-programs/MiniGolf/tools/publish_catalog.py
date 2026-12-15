#!/usr/bin/env python3
"""Run as the API service user on uzenet.us after copying a verified release.

Uses the deployed AccountStore publication API and an existing founder ID.
Never reads account passwords, device keys or the service session secret.
"""
import argparse
import hashlib
import os
from pathlib import Path
import sqlite3
import sys

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('image',type=Path)
    p.add_argument('--api-dir',type=Path,default=Path('/opt/uzenet/uzenet-api'))
    p.add_argument('--database',type=Path,default=Path('/var/lib/uzenet/accounts.db'))
    p.add_argument('--rom-dir',type=Path,default=Path('/var/lib/uzenet/roms'))
    p.add_argument('--backup',type=Path,required=True)
    p.add_argument('--actor',type=int,required=True)
    p.add_argument('--build',type=int,required=True)
    p.add_argument('--version',default='1.5')
    args=p.parse_args();sys.path.insert(0,str(args.api_dir))
    from account_store import AccountStore
    from rom_identity import validate_uze_identity
    data=args.image.read_bytes();assert validate_uze_identity(data,'MINIGLF1',args.build)
    sha=hashlib.sha256(data).hexdigest()
    with sqlite3.connect(f'file:{args.database}?mode=ro',uri=True) as db:
        assert db.execute('SELECT 1 FROM account_founders WHERE user_id=?',(args.actor,)).fetchone()
        assert not args.backup.exists()
        with sqlite3.connect(args.backup) as backup:db.backup(backup)
        os.chmod(args.backup,0o600)
    store=AccountStore(str(args.database),'unused-for-official-rom-publication-only')
    old=store.get_official_rom_by_room_id('MINIGLF1',include_unpublished=True)
    if old and old['build']==args.build and old['sha256']==sha:
        print('Already published:',old['id'],sha);return
    name=f'minigolf-{args.build}-{sha[:16]}.uze';path=args.rom_dir/name
    with path.open('xb') as out:
        out.write(data);out.flush();os.fsync(out.fileno())
    os.chmod(path,0o640)
    values=('MINIGLF1',args.build,'MiniGolf',args.version,
        'Nine-hole ghost-ball multiplayer with keyboard chat, a native 6x8 text HUD, named matchups and live opponent aiming.',
        'v1.5 accelerates collision checks, repeated course textures, circles, diagonal lines and turn banners without added SRAM. All-nine-hole chat-open performance results are included in the release documentation. Native 39-column 6x8 text panel below the full course bitmap; unused trailing rows return CPU time to gameplay. Enter to chat, Backspace to edit, Escape to cancel; up to 35 printable characters using a Uzebox PS/2 keyboard adapter on port 2. Fixed 60 Hz game updates, live opponent aiming, player-profile names and mixed mouse/joypad input. Verified keyboard-wire chat during shots and paired AVR TLS/UDP tests; physical hardware unqualified.',
        'MINIGOLF.UZE',name,len(data),sha,'maintenance')
    try:
        if old:row=store.update_official_rom(args.actor,old['id'],*values)
        else:row=store.create_official_rom(args.actor,*values)
    except BaseException:
        path.unlink();raise
    print('Published MiniGolf:',row['id'],row['build'],sha)
if __name__=='__main__':main()
