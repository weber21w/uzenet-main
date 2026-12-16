#!/usr/bin/env python3
"""Install optional build-5 validation files; never modify ROM/catalog/cards."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import sys
import tempfile

SHA='d69bfedc557688cbe00fb5bf250c93b2c7f1b9334d0152bb1c2b553e57bae961'

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('stage',type=Path);p.add_argument('--publish',action='store_true');args=p.parse_args()
    manifest=json.loads((args.stage/'manifest.json').read_text());public=args.stage/'public'
    assert manifest['directory']=='uze8ball-build5-race3' and manifest['rom_sha256']==SHA
    assert manifest['room_rom_id']=='UZE8BALL' and manifest['catalog_id']==43 and manifest['rom_build']==5
    for name,expected in manifest['files'].items():
        assert Path(name).name==name and hashlib.sha256((public/name).read_bytes()).hexdigest()==expected
    proof=json.loads((public/'validation.json').read_text())
    assert proof['passed'] and proof['race_to']==3 and proof['all_shots_timing_passed'] and proof['videos_finalized']
    assert proof['controller_only'] and proof['state_writes']==0 and proof['rom_sha256']==SHA
    assert proof['published_rom_sha256']==SHA and not proof['candidate']
    assert proof['rack_scenarios']=='ordinary shot search'
    assert all(s['timing_passed']for s in proof['shots'])
    assert all(s['state']==13 and s['over'] and not s['error'] and max(s['wins'])==3 for s in proof['final'])
    assert proof['final'][0]['wins']==proof['final'][1]['wins']
    review=json.loads((public/'video-analysis.json').read_text())
    assert len(review)==2 and all(v['passed'] and not v['isolated_mass_ball_dropout_frames']for v in review)
    for v in review:
        assert v['frames_checked']>=proof['emulated_fields']-2000
        assert not v['unexplained_pocket_core_change_frames']
        assert v['pocket_core_change_frames']==v['reviewed_pocket_occlusion_frames']
        if v['reviewed_pocket_occlusion_frames']:
            e=v['pocket_review'];assert hashlib.sha256((public/e['evidence']).read_bytes()).hexdigest()==e['evidence_sha256']
    sys.path.insert(0,'/opt/uzenet/uzenet-api');from account_store import AccountStore
    store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
    original=store.get_official_rom_by_room_id('UZE8BALL',include_unpublished=True)
    assert original['id']==43 and original['build']==5 and original['sha256']==SHA and original['published']
    if not args.publish:
        print(json.dumps(dict(ready=True,files=len(manifest['files']),rom_unchanged=True)));return
    parent=Path('/opt/uzenet/uzenet-site/downloads');target=parent/manifest['directory'];assert not target.is_symlink()
    if target.exists():
        assert all(hashlib.sha256((target/name).read_bytes()).hexdigest()==sha for name,sha in manifest['files'].items())
    else:
        temporary=Path(tempfile.mkdtemp(prefix='.uze8ball-race3-',dir=parent))
        try:
            for name in manifest['files']:shutil.copyfile(public/name,temporary/name);(temporary/name).chmod(0o644)
            temporary.chmod(0o755);os.rename(temporary,target)
        finally:
            if temporary.exists():shutil.rmtree(temporary)
    assert store.get_official_rom_by_room_id('UZE8BALL',include_unpublished=True)==original
    result=dict(published=True,rom_unchanged=True,catalog_unchanged=True,
        evidence='https://uzenet.us/downloads/uze8ball-build5-race3/validation.json',rom_sha256=SHA)
    (args.stage/'published.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result))

if __name__=='__main__':main()
