"""Run on uzenet.us beside reviewed bundles/footprint.json; defaults to preflight.
Uses the site's audited AccountStore release API, never edits catalog rows directly.
"""
from pathlib import Path
import argparse, hashlib, json, os, sqlite3, sys

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--publish',action='store_true')
    args=p.parse_args()
    sys.path.insert(0,'/opt/uzenet/uzenet-api')
    from account_store import AccountStore
    from app import UzeNetApplication
    base=Path(__file__).resolve().parent
    evidence=json.loads((base/'footprint.json').read_text())
    store=AccountStore.__new__(AccountStore)
    store.database_path='/var/lib/uzenet/accounts.db'
    planned=[]
    for edition,identity,name in [('midi','MB4MIDI0','MGABMBER.UZE'),('ex','MB4ADPC0','MGABMB4X.UZE')]:
        blob=(base/name).read_bytes();digest=hashlib.sha256(blob).hexdigest()
        assert digest==evidence['editions'][edition]['trial_sha256']
        assert identity.encode()+bytes([3,0,0,0]) in blob[512:]
        UzeNetApplication._validate_uze_blob(blob)
        UzeNetApplication._validate_uzenet_release_identity(blob,identity,3)
        old=store.get_official_rom_by_room_id(identity,include_unpublished=True)
        assert old and old['published'] and (old['build']==2 or (old['build']==3 and old['sha256']==digest)), 'Unexpected catalog state'
        planned.append((edition,identity,name,blob,digest,old))
    print(json.dumps({'preflight':'passed','releases':[(x[1],x[4]) for x in planned]}))
    if not args.publish:return
    with store.connect() as db:
        actors=db.execute('SELECT user_id FROM account_founders').fetchall()
        assert len(actors)==1, 'Deployment requires an unambiguous founder audit identity'
        actor=actors[0][0]
    backup=base/'accounts-before-publication.db'
    if not backup.exists():
        fd=os.open(backup,os.O_CREAT|os.O_EXCL|os.O_WRONLY,0o600);os.close(fd)
        with sqlite3.connect(store.database_path) as db,sqlite3.connect(backup) as target:db.backup(target)
    reports=[]
    for edition,identity,name,blob,digest,old in planned:
        if old['sha256']==digest:result=old
        else:
            roms=Path('/var/lib/uzenet/roms')
            target=roms/('megabomber-'+edition+'-'+digest+'.uze')
            if target.exists():assert hashlib.sha256(target.read_bytes()).hexdigest()==digest
            else:
                with target.open('xb') as out:out.write(blob)
            target.chmod(0o640);owner=roms.stat();os.chown(target,owner.st_uid,owner.st_gid)
            result=store.update_official_rom(actor,old['id'],identity,3,
                'MegaBomber '+edition.upper()+' - Ready lobby test','Ready lobby test 2026-10-24',
                'Experimental one-to-four-human UzeNet lockstep on PER USUAL (MAP0), with lobby names, unanimous readiness and CPU fill.',
                'Requires this same edition/build, SPI RAM, ready-lockstep profile 10 in Room and the endpoint. Browser CUzeboxEX includes the endpoint update; physical modules require matching firmware. '
                'Each console uses controller port 1. Choose UZENET; joined names appear in the lobby. Press START to ready up. All joined humans must be ready; empty seats become CPUs. New arrivals before starting clear ready votes. '
                'All 30 ROM records rebuilt with emulator loading/flash acceleration hints and normal-speed restoration before menus/network waits; hints use zero SRAM. Two-frame input delay; negotiates 9600 to 115200; retains 36 RAM tiles and 64-byte RX buffer. '
                'Names use up to 13 uppercase characters with PLAYER fallback. '
                'MAP0 only online; mid-match joining, round-boundary CPU replacement and online child-ROM handoff are NOT enabled. '
                'Host policy tests, mixer timing and both AVR builds passed. Physical four-console play, '
                'the roster on hardware and peak stack use are not yet verified. '
                'Keep the downloaded filename on the SD card. MIDI and EX rooms are separate.',
                name,target.name,len(blob),digest,'local-deploy')
        reports.append({k:result[k] for k in ('id','room_rom_id','title','build','sha256','published')})
    (base/'publication.json').write_text(json.dumps(reports,indent=2)+'\n')
    print(json.dumps(reports))

if __name__=='__main__':main()
