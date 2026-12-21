"""Bind southern controller evidence to merged programs/assets without changes."""
import argparse,hashlib,json,re
from pathlib import Path
from check_north_validation_transfer import entries,network_only
ROOT=Path(__file__).resolve().parents[1]
def sha(data):return hashlib.sha256(data).hexdigest()
def check(tested_root):
    current=(ROOT/'default/chain-overworld/LINKAWAK.UZE').read_bytes();tested=(tested_root/'default/chain-overworld/LINKAWAK.UZE').read_bytes()
    evidence=json.loads((tested_root/'default/chain-overworld/bottle-south-results.json').read_text())
    assert evidence['passed'] and evidence['rom_sha256']==sha(tested)
    for key in ('canonical_southern_room_entry','no_encounter_setup_writes','moblin_defeated','key_chest_earned','opened_chest_source_pixels_and_reentry'):assert evidence[key],key
    assert evidence['native_source_ai_updates']==128 and len(evidence['source_screens'])>=7
    assert evidence['worst_cycles']<212800 and evidence['stack_guard_untouched_bytes']>=64
    programs={};ids=[]
    current_id=int(re.search(r'NETWORK_COMPAT 0x([0-9a-f]+)',(ROOT/'default/combat/network-id.h').read_text())[1],16)
    for folder,name in (('chain-overworld','combat.bin'),('chain-tail','combat.bin'),('chain-boss','boss.bin'),('chain-hideout','combat.bin'),('chain-field','combat.bin'),('chain-bottle','combat.bin')):
        a=(ROOT/'default'/folder/name).read_bytes();b=(tested_root/'default'/folder/name).read_bytes()
        if a==b:comparison=dict(byte_identical=True)
        elif folder in ('chain-overworld','chain-tail'):
            comparison=network_only(a,b);assert int(comparison['current_network_id'],16)==current_id;ids.append(int(comparison['tested_network_id'],16))
        else:raise AssertionError(('Private program changed',folder,sha(a),sha(b)))
        programs[folder]=comparison|dict(current_sha256=sha(a),tested_sha256=sha(b))
    assert not ids or (len(ids)==2 and ids[0]==ids[1]),ids
    a,b=entries(current),entries(tested);assert set(a)==set(b);assets={}
    for name in a:
        if name.endswith('.UZE'):continue
        assert a[name]==b[name],name;assets[name]=sha(a[name])
    assert len(assets)==64
    report=dict(passed=True,current_uze_sha256=sha(current),native_tested_uze_sha256=sha(tested),program_comparison=programs,asset_sha256=assets,asset_count=len(assets),all_runtime_assets_identical=True,source_evidence=evidence,validation_scope='Southern Moblin room controller entry,128 original movement/collision updates, source rasters, real HP2 defeat, source-length enclosed crystal reach, Small Key chest/dialogue and original opened backing after door reentry. Whole dungeon, canonical Mimic loop and full merged regression remain separate.',whole_game_playable=False,hardware_validated=False)
    (ROOT/'default/chain-overworld/south-validation-transfer.json').write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('tested_root',type=Path);args=p.parse_args();print(json.dumps(check(args.tested_root.resolve()),indent=2))
