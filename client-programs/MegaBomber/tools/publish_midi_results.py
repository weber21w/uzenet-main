"""Guarded MIDI build-9 catalog publication; run beside the accepted bundle."""
from pathlib import Path
import argparse
import hashlib
import json
import os
import shutil
import sqlite3
import struct
import sys
import zlib

BUILD=9
DIGEST='2bb201ce659ed49801343a3898f4ac1601bcf66d83b54c933b4af7de1aa99277'
PREVIOUS='398f97efb102627e501e474a732407fd1994b4f7b88604ac5d7ae62c6738068e'
EX_DIGEST='c3a3dd1d7c9d01f54598d92b9b12d0177e2393261cb383a21dc125678bc1ede8'
RELEASE='megabomber-midi-results-20261215'


def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--publish',action='store_true');args=parser.parse_args()
    base=Path(__file__).resolve().parent
    accepted=json.loads((base/'acceptance.json').read_text())
    report=json.loads((base/'build-report.json').read_text())
    blob=(base/'MGABMBER.UZE').read_bytes()
    assert sha(base/'MGABMBER.UZE')==accepted['package_sha256']==report['package_sha256']==DIGEST
    assert accepted['passed'] and accepted['build']==BUILD and len(blob)==2052608
    assert accepted['online_maps']==accepted['local_maps']==list(range(29))
    assert accepted['music_streams']==11 and accepted['music_cache_bytes']==35995
    assert report['intro_rebuilt'] and report['music_cache_updated']
    assert accepted['runtime_audio']['embedded_music_cache_matches']
    assert accepted['native_mixer']['actual_AVR_mixer_cases']==85
    assert accepted['native_mixer']['samples_exact']==174080
    assert accepted['header_guard_cases']==360 and accepted['boot_guard_cases']==175
    assert all(not item['hit']for item in accepted['stack']['stack_watch'])
    for name in('online','local','runtime_audio','stack'):
        assert accepted[name]['passed'] and accepted[name]['rom_sha256']==DIGEST
    for name in('online','local'):
        rounds=accepted[name]['three_victory_match']
        assert len(rounds)==3 and rounds[-1]['returned_to_setup']
    assert min(accepted['online']['gameplay_hz'])>=59
    assert accepted['program_equivalence']['title_unchanged'] and accepted['program_equivalence']['cached_assets_unchanged']
    for row in accepted['online']['three_victory_match']:
        assert all(n<=(135 if row['victory']==3 else 110)for n in row['frontend_to_input_frames'])
    tracks=json.loads((base/'tracks.json').read_text())
    assert len(tracks['tracks'])==11 and tracks['music_sha256']==accepted['music_sha256']
    assert all(row['written_pages']==[row['expected_changed_pages']]*2 for row in accepted['online']['sweep'])
    assert blob[0x199]==2 and struct.unpack_from('<I',blob,405)[0]==len(blob)-61952
    records=[0]+[(i+1)*61952 for i in range(29)]+[report['arena0_sector']*512]
    for at in records:
        size=struct.unpack_from('<I',blob,at+8)[0]
        assert blob[at:at+6]==b'UZEBOX' and 0<size<=61440
        assert zlib.crc32(blob[at+512:at+512+size])==struct.unpack_from('<I',blob,at+334)[0]
    assert b'MB4MIDI0'+bytes([BUILD,0,0,0])in blob[61952+512:2*61952]
    for line in(base/'SHA256SUMS.txt').read_text().splitlines():
        digest,name=line.split('  ');assert sha(base/name)==digest
    assert accepted['source_rebuild']['passed'] and accepted['source_rebuild']['package_byte_identical']
    sys.path.insert(0,'/opt/uzenet/uzenet-api')
    from account_store import AccountStore
    from app import UzeNetApplication
    UzeNetApplication._validate_uze_blob(blob)
    UzeNetApplication._validate_uzenet_release_identity(blob,'MB4MIDI0',BUILD)
    store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
    old=store.get_official_rom_by_room_id('MB4MIDI0',include_unpublished=True)
    ex=store.get_official_rom_by_room_id('MB4ADPC0',include_unpublished=True)
    assert old and old['id']==20 and old['published']
    assert (old['build']==8 and old['sha256']==PREVIOUS)or(old['build']==BUILD and old['sha256']==DIGEST),'MIDI catalog changed; inspect before publication'
    assert ex and ex['id']==21 and ex['build']==7 and ex['sha256']==EX_DIGEST,'EX catalog changed'
    public=Path('/opt/uzenet/uzenet-site/downloads')/RELEASE
    files=['MGABMBER.UZE','README.txt','acceptance.json','build-report.json','source.tar.gz','SHA256SUMS.txt',
           'complete-soundtrack.mp3','megabomber-midi-full-tracks.zip','tracks.json']
    if public.exists():
        assert all(sha(public/name)==sha(base/name)for name in files),'Existing release differs'
    url='https://uzenet.us/downloads/'+RELEASE+'/MGABMBER.UZE'
    print(json.dumps({'preflight':'passed','build':BUILD,'sha256':DIGEST,'url':url}),flush=True)
    if not args.publish:return
    backup=base/'accounts-before-publication.db'
    if not backup.exists():
        fd=os.open(backup,os.O_CREAT|os.O_EXCL|os.O_WRONLY,0o600);os.close(fd)
        with sqlite3.connect(store.database_path)as db,sqlite3.connect(backup)as target:db.backup(target)
    if not public.exists():
        temporary=public.with_name('.'+RELEASE+'-staging');temporary.mkdir(exist_ok=True,mode=0o755)
        for name in files:shutil.copyfile(base/name,temporary/name);(temporary/name).chmod(0o644)
        os.replace(temporary,public)
    if old['sha256']!=DIGEST:
        roms=Path('/var/lib/uzenet/roms');target=roms/('megabomber-midi-'+DIGEST+'.uze')
        if target.exists():assert sha(target)==DIGEST
        else:
            with target.open('xb')as stream:stream.write(blob)
        owner=roms.stat();os.chown(target,owner.st_uid,owner.st_gid);target.chmod(0o640)
        with store.connect()as db:
            founders=db.execute('SELECT user_id FROM account_founders').fetchall();assert len(founders)==1
        old=store.update_official_rom(founders[0][0],20,'MB4MIDI0',BUILD,
            'MegaBomber MIDI - All maps online','Resident network 9 / quicker results (2026-12-15)',
            'Quicker trophy results, refreshed native MIDI audio and 29 online arenas in one UZE.',
            'Every console needs MIDI build 9. MIDI and EX rooms are separate. Copy only MGABMBER.UZE to SD; requires 128 KiB SPI RAM and the current UzeNet endpoint. '
            'Choose UZENET, confirm one local controller, then START in Ready. The first human selects rules/maps; any human advances trophies. Empty seats become CPUs and clients share their planning. '
            'The trophy settling hold is shorter and final results accept START without waiting for the trophy music to finish. Build 8 audio is retained. Optional full-length music previews are provided with the download. '
            'The title and cached music are rebuilt together. After the title, map/menu/result transitions preserve the live session and write only changed flash pages. '
            'All 29 local and paired online maps, three-victory results, native hurry/draw cues, music-cache identity and stack guards passed. Paired emulators measured 60 updates/s on MAP2 and SANDMAN. Hardware, WAN latency and four-console runtime remain unqualified. Online pause, late joins and CPU replacement are disabled.',
            'MGABMBER.UZE',target.name,len(blob),DIGEST,'local-deploy')
    result={name:old[name]for name in('id','room_rom_id','title','build','sha256','published')}
    result['EX_unchanged']=store.get_official_rom_by_room_id('MB4ADPC0',include_unpublished=True)['sha256']==EX_DIGEST
    assert result['EX_unchanged']
    (base/'publication.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result),flush=True)


if __name__=='__main__':main()
