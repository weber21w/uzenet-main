"""Bind build-68 water recovery, ABI checks and CPU measurements to sources."""
from pathlib import Path
import hashlib
import json
import subprocess

root=Path(__file__).resolve().parents[1];base=root/'tests/build'
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def read(name):return json.loads((base/name).read_text())
def sources(data,reference67=False):
    for name,value in data['source_sha256'].items():
        path=root/name
        if reference67 and name in ['gameplay/jnb_bot.S','gameplay/jnb_bot_nav.S','gameplay/jnb_bot_routes.inc']:
            path=base/'bot-nav68-reference67'/Path(name).name
        assert sha(path)==value,name
def timing(cases):
    ticks=sorted(case[4] for case in cases)
    return {'cases':len(cases),'reached':sum(case[3] for case in cases),'timeouts':sum(not case[3] for case in cases),
            'mean_ticks':sum(ticks)/len(ticks),'total_ticks':sum(ticks),'p95_ticks':ticks[int(len(ticks)*.95)],
            'p99_ticks':ticks[int(len(ticks)*.99)],'maximum_single_bot_cycles':max(case[5] for case in cases)}

rom=root/'default/JUMPNBMP.UZE';digest=sha(rom)
assert json.loads((root/'official-rom.json').read_text())['build']==68
assert all(sha(root/'default'/name)==digest for name in ['JumpnBump.uze','JumpnBump-uzenet.uze'])
old_rom=base/'bot-nav68-reference67/JUMPNBMP.UZE'
previous=json.loads((root/'tests/bot_icy_platform_measurement.json').read_text())
assert previous['build']==67 and previous['rom_sha256']==sha(old_rom)
assert rom.read_bytes()[121*512:]==old_rom.read_bytes()[121*512:]
for name in ['jnb_bot_routes.inc','jnb_bot_routes.h','BOT_ROUTES_BASELINE.json','jnb_bot_waypoints.json','jnb_bot.S']:
    assert sha(root/'gameplay'/name)==sha(base/'bot-nav68-reference67'/name),name
graph=json.loads((root/'gameplay/BOT_ROUTES_BASELINE.json').read_text())
assert len(graph['nodes'])==28 and len(graph['edges'])==99 and graph['alternate_routes']==341 and graph['data_bytes']==463
subprocess.run(['python3',root/'tests/validate_bot_routes.py',root/'default/JumpnBump.elf'],check=True)
before_names=['bot-nav67-point16','bot-nav67-fresh','bot-nav68-fresh67']
after_names=['bot-nav68-final','bot-nav68-fresh-final']
before=[read(name+'/results.json') for name in before_names];after=[read(name+'/results.json') for name in after_names]
for data in before+after:
    assert data['passed'] and data['fixture_sha256']==sha(root/'tests/bot_nav_fixture_points.h')
    sources(data,reference67=data in before)
assert before[-1]['reference_directory']=='tests/build/bot-nav68-reference67'
old_cases=sum([read(name+'/cases.json') for name in before_names],[])
new_cases=sum([read(name+'/cases.json') for name in after_names],[])
assert len(old_cases)==len(new_cases)==20384 and all(a[:3]==b[:3] for a,b in zip(old_cases,new_cases))
assert sum(c[3] for c in old_cases)==20300 and sum(c[3] for c in new_cases)==20304
assert sum(c[4] for c in old_cases)==6854130 and sum(c[4] for c in new_cases)==6853145
recovered=sum(not a[3] and bool(b[3]) for a,b in zip(old_cases,new_cases))
regressed=sum(bool(a[3]) and not b[3] for a,b in zip(old_cases,new_cases))
assert (recovered,regressed)==(5,1)
walk=read('bot-nav68-walk/results.json')
assert walk['passed'] and walk['deterministic_replay'] and walk['cases']==1568 and walk['reached']==1562
assert read('bot-nav68-walk/cases.json')==new_cases[:1568];sources(walk)
unit=read('bot-nav68-final-unit/results.json');assert unit['passed'] and unit['cases']==330816;sources(unit)
rejected=read('bot-nav68-water/results.json')
assert rejected['passed'] and rejected['cases']==17248 and rejected['reached']==16975
for name in ['jnb_bot.S','jnb_bot_nav.S','jnb_bot_routes.inc']:
    assert sha(base/'bot-nav68-rejected/all-water'/name)==rejected['source_sha256']['gameplay/'+name]
budget_before=read('bot-nav68-wet-budget67/results.json');budget_after=read('bot-nav68-wet-budget/results.json')
for data in [budget_before,budget_after]:
    assert data['passed'] and data['cases']==49152;sources(data)
    assert all(phase['scenes']==16384 for phase in data['phases'].values())
assert budget_after['phases']['wet_walking']['combined_peak_cycles']==13516
assert budget_before['phases']['wet_walking']['combined_peak_cycles']==8675
checks={name:read('bot-nav68-'+name+'/results.json') for name in ['host','local','client']}
cuex=checks['host']['cuex']
for data in [*before,*after,walk,unit,budget_before,budget_after,*checks.values()]:
    assert data['cuex']['uses_current_checkout']
    assert all(cuex['source_sha256'][name]==value for name,value in data['cuex']['source_sha256'].items())
for name,value in cuex['source_sha256'].items():assert sha(Path(cuex['source_path'])/name)==value,name
for name,data in checks.items():
    assert data['passed'] and data['complete'] and data['build']==68 and data['rom_sha256']==digest
    assert data['attempts']==(20000 if name=='host' else 2000) and data['pixel_oracle_attempts']==data['attempts']
    assert not any(data[key] for key in ['late','invalid_load_attempts','blocked_raster_entries','network_pump_blocked_rasters'])
    assert data['network_pump_calls']==data['network_pump_restore_checks'] and data['profiled_stack_headroom']>0
assert checks['local']['simulation_budget']['maximum_bot_slots']==3
assert checks['local']['simulation_budget']['input_calls']==2000
assert checks['host']['simulation_budget']['maximum_bot_slots']==0
assert checks['client']['simulation_budget']['input_calls']==checks['client']['simulation_budget']['physics_calls']==0
assert checks['client']['butterfly_drawn_updates']>500
delivery=checks['client']['network_delivery_audit']
assert delivery['offered_records']==delivery['accepted_after_drain'] and not delivery['peer_queue_bytes_after_drain']
for name in ['motion-browser.json','respawn-browser.json']:
    data=read(name);assert data['passed'] and data['rom_sha256']==digest
audit=read('assembly68-audit/results.json')
assert audit['passed'] and audit['candidate_rom_sha256']==digest and audit['linked_objects']==43
assert not audit['production_c_compile_commands'] and audit['untuned_import_flash_byte_identical_to_build54']
private=read('kernel68-private-audit.json')
assert private['passed'] and private['rom_sha256']==digest and not private['uses_shared_kernel_sources']
size=subprocess.check_output(['avr-size',root/'default/JumpnBump.elf'],text=True).splitlines()[-1].split()
assert (int(size[0])+int(size[1]),int(size[1])+int(size[2]))==(61436,3871)
release=read('release57/source-manifest.json')
for name in ['tools/build_spi_bulk.py','kernel/spiram.s']:
    assert sha(root/name)==release['uzenet-master/client-programs/JumpnBump/'+name]
build=(base/'assembly68-build.log').read_text()
for text in ['PASS source-row alignment:','PASS memory:','Mode 18 linked CALL timing validation: PASS',
             'PASS linked bot routes:','PASS mixed-choice route cost bound:']:assert text in build
names=['gameplay/jnb_bot_nav.S','gameplay/jnb_bot_nav_ref.inc','tests/avr_bot_nav_test.c','tests/run_avr_bot_nav.py',
       'tests/avr_bot_water_budget.c','tests/run_avr_bot_water_budget.py','tests/validate_bot_routes.py',
       'tools/summarize_bot_water_recovery.py','official-rom.json']
report={
    'build':68,'published':False,'public_build':62,'rom_sha256':digest,
    'change':'At the next bot decision in water, replace a stale walking intention while retaining committed jump/swim intentions. Fold tagged-water arrival arithmetic, use T for the fresh-plan flag, and omit redundant nearest-ID initialization under a validated mixed-X-parity contract.',
    'unit_cases':330816,'new_structured_water_cases':65536,
    'unit_scope':'Existing 265280 policy/helper/nearest-coordinate/ABI cases plus 65536 structured water-arrival cases: every representable coarse Y, eight alignment positions, all water/ground/ready combinations, both commitment types and four timer phases.',
    'existing_twenty_two_seeds':{'before':timing(old_cases[:17248]),'after':timing(new_cases[:17248])},
    'fresh_four_seeds':{'seeds':after[-1]['seeds'],'before':timing(old_cases[17248:]),'after':timing(new_cases[17248:])},
    'combined':{'before':timing(old_cases),'after':timing(new_cases),'recovered_routes':recovered,'new_timeouts':regressed,'net_additional_completions':4},
    'navigation_scope':'26 seeds, all fixed 28x28 physical platform pairs, 1800-tick cap retained in means/percentiles. This is a small aggregate completion gain; individual outcomes can regress. Not a combat-quality or exhaustive navigation guarantee.',
    'deterministic_original_seed_replay':True,
    'rejected_all_water_replanning':{'cases':17248,'timeouts_before':82,'timeouts_after':273,'sources':'tests/build/bot-nav68-rejected/all-water'},
    'simultaneous_decision_timing':{'scenes_per_build':49152,'before':budget_before['phases'],'after':budget_after['phases'],
                                   'worst_after_ms':13516*1000/28636360,
                                   'scope':budget_after['scope'],
                                   'limitation':'Headless timing without interrupts. Wet walking intentionally performs three replans and costs more CPU than retaining stale intentions; it is distinct from the renderer deadline interval.'},
    'standard_headless_simulation_after':walk['simulation_budget'],
    'render_updates':24000,'render_misses':0,
    'render_checks':{name:{key:data[key] for key in ['attempts','minimum_margin_cycles','profiled_stack_bytes',
                    'profiled_stack_headroom','simulation_budget','butterfly_drawn_updates']} for name,data in checks.items()},
    'render_scope':'Maximum 36-tile host/local load and mixed client. Local executes three bots; host peer occupies four human slots; client receives authoritative worlds without local physics. Emulated deadlines, not displayed FPS or hardware certification.',
    'client_delivery':delivery,'browser_motion_and_respawn_passed':True,
    'flash_bytes':61436,'flash_free_bytes':4,'flash_bytes_added':2,'static_sram_bytes':3871,'new_persistent_sram_bytes':0,'native_link_objects':43,
    'waypoints_and_route_data_unchanged':True,'routing_data_bytes':463,
    'assembly_contracts':['Opposite X parities guarantee at least one even nearest score below 255, initializing the best ID before return.',
                          'Only CLT/SET in the decision routine write the fresh-plan T flag; helpers retain it and private interrupt paths preserve T.',
                          'Tagged-water Y minus actor Y plus 2 is computed with a single 126 subtraction; the original goal register is retained.'],
    'sd_audio_bundle_unchanged':True,'bulk_spi_sources_unchanged':True,'private_kernel_uses_shared_sources':False,
    'limitations':['80 of 20384 trials still time out.','Five failures recover and one previously completed trial regresses.',
                   'Water recovery adds CPU work; the three-bot worst measured combined scene is 13516 cycles without interrupts.',
                   'No true line-of-sight model yet.','Four application flash bytes remain.',
                   'No real internet startup/late-join validation; existing E1 startup issue remains outside this change.'],
    'source_sha256':{name:sha(root/name) for name in names},'cuex':cuex,
}
(root/'tests/bot_water_recovery_measurement.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({key:value for key,value in report.items() if key not in ['source_sha256','cuex','render_checks']},indent=2))
