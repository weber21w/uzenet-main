"""Bind the full focused crystal-room evidence to a rebuilt merged bundle.

Every private image and asset must be identical. Root/Tail may be identical or
change only their matching four NETWORK_COMPAT load literals.
"""
import argparse,hashlib,json,re
from pathlib import Path
from check_north_validation_transfer import entries,network_only
ROOT=Path(__file__).resolve().parents[1]
def sha(data):return hashlib.sha256(data).hexdigest()
def check(tested_root):
    current=(ROOT/'default/chain-overworld/LINKAWAK.UZE').read_bytes();tested=(tested_root/'default/chain-overworld/LINKAWAK.UZE').read_bytes()
    evidence=json.loads((tested_root/'default/chain-overworld/bottle-east-results.json').read_text())
    assert evidence['passed'] and evidence['rom_sha256']==sha(tested)
    for k in ('controller_only_crystal_route','global_state_and_reentry','earned_beak_owl_hint','death_reset_and_beak_retained','fresh_entrance_reset_from_valid_marker'):assert evidence[k],k
    assert evidence['source_transition_fields']==18 and evidence['native_spark_source_updates']==1024
    assert evidence['worst_cycles']<212800 and evidence['stack_guard_untouched_bytes']>=64
    paths={'chain-overworld':'combat.bin','chain-tail':'combat.bin','chain-boss':'boss.bin','chain-hideout':'combat.bin','chain-field':'combat.bin','chain-bottle':'combat.bin'}
    def fingerprint(folder):return int(re.search(r'NETWORK_COMPAT 0x([0-9a-f]+)',(folder/'default/combat/network-id.h').read_text())[1],16)
    new_id,old_header_id=fingerprint(ROOT),fingerprint(tested_root);comparisons={};tested_ids=[]
    for folder,name in paths.items():
        a=(ROOT/'default'/folder/name).read_bytes();b=(tested_root/'default'/folder/name).read_bytes()
        if a==b:
            r=dict(byte_identical=True)
            if folder in ('chain-overworld','chain-tail'):
                tested_ids.append(new_id)
        elif folder in ('chain-overworld','chain-tail'):
            r=network_only(a,b);assert int(r['current_network_id'],16)==new_id
            tested_ids.append(int(r['tested_network_id'],16))
        else:raise AssertionError(('Private program changed',folder,sha(a),sha(b)))
        r.update(current_sha256=sha(a),tested_sha256=sha(b));comparisons[folder]=r
    assert len(tested_ids)==2 and tested_ids[0]==tested_ids[1],tested_ids
    a,b=entries(current),entries(tested);assert set(a)==set(b);assets={}
    for name in a:
        if name.endswith('.UZE'):continue
        assert a[name]==b[name],name;assets[name]=sha(a[name])
    assert len(assets)==64
    report=dict(passed=True,current_uze_sha256=sha(current),native_tested_uze_sha256=sha(tested),program_comparison=comparisons,
        current_header_network_id=hex(new_id),tested_header_network_id=hex(old_header_id),tested_actual_root_tail_network_id=hex(tested_ids[0]),
        tested_header_is_not_compiled_identity=(old_header_id!=tested_ids[0]),asset_count=len(assets),asset_sha256=assets,all_runtime_assets_identical=True,source_evidence=evidence,
        validation_scope='Focused controller crystal-room, earned Stone Beak owl hint, source Spark motion, entrance/death crystal reset. Full merged regression remains separate.',whole_game_playable=False,hardware_validated=False)
    (ROOT/'default/chain-overworld/east-validation-transfer.json').write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('tested_root',type=Path);args=p.parse_args();print(json.dumps(check(args.tested_root.resolve()),indent=2))
