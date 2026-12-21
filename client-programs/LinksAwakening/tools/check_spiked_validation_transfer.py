"""Bind Spiked Beetle controller evidence to merged programs/assets without changes."""
import argparse,hashlib,json,re
from pathlib import Path
from check_north_validation_transfer import entries,network_only
ROOT=Path(__file__).resolve().parents[1]
def sha(data):return hashlib.sha256(data).hexdigest()
def check(tested_root,canonical=False):
    current=(ROOT/'default/chain-overworld/LINKAWAK.UZE').read_bytes();tested=(tested_root/'default/chain-overworld/LINKAWAK.UZE').read_bytes()
    evidence=json.loads((tested_root/'default/chain-overworld'/('bottle-spiked-canonical-results.json' if canonical else 'bottle-spiked-results.json')).read_text())
    assert evidence['passed'] and evidence['rom_sha256']==sha(tested)
    source_evidence=evidence
    if canonical:
        for key in ('canonical_mimic_return_loop','no_encounter_setup_writes','floating_powder_collected','both_mimics_defeated','original_fixed_blocks_preserved','real_return_key_collected'):assert evidence[key],key
        assert evidence['worst_cycles']<212800 and evidence['stack_guard_untouched_bytes']>=64
        evidence=evidence['canonical_spiked']
        assert evidence['passed'] and evidence['earned_key_from_canonical_return']
        assert evidence['isolated_room34_selector_and_one_key_setup'] is False
    for key in ('no_encounter_actor_or_hp_writes','both_actual_shield_flips','both_hp2_sword_defeats','one_key_spent_for_paired_door','death_history_reentry'):assert evidence[key],key
    assert evidence['native_source_ai_updates']==128 and len(evidence['source_rasters'])>=6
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
    scope=('Controller southern loop: powder/button/key chest, both Mimic defeats, fixed-block return and real return-key pickup, repeated southern route, both HP2 Beetle shield/sword defeats and earned-key paired north door/free reentry. Upstream route fixture remains; this is not whole-game startup progression.' if canonical else 'Focused source room35:128 original movement/gravity/state updates,6 source rasters, actual shield flips and both HP2 sword defeats, one-key paired north-door unlock/free reentry and death history. Setup explicitly uses room34 selector and one-key grant before controller entry; the earned-key canonical route and full merged regression remain separate.')
    report=dict(passed=True,current_uze_sha256=sha(current),native_tested_uze_sha256=sha(tested),program_comparison=programs,asset_sha256=assets,asset_count=len(assets),all_runtime_assets_identical=True,source_evidence=source_evidence,validation_scope=scope,whole_game_playable=False,hardware_validated=False)
    (ROOT/'default/chain-overworld'/('spiked-canonical-validation-transfer.json' if canonical else 'spiked-validation-transfer.json')).write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('tested_root',type=Path);p.add_argument('--canonical',action='store_true');args=p.parse_args();print(json.dumps(check(args.tested_root.resolve(),args.canonical),indent=2))
