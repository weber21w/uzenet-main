"""Check build-69 left-shelf placement with fixed-target and timing evidence."""
from pathlib import Path
import hashlib,json,subprocess
root=Path(__file__).resolve().parents[1];base=root/'tests/build'
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def read(name):return json.loads((base/name).read_text())
def sources(data,reference68=False):
    for name,value in data['source_sha256'].items():
        path=base/'bot-nav69-reference68'/Path(name).name if reference68 and name in ['gameplay/jnb_bot.S','gameplay/jnb_bot_nav.S','gameplay/jnb_bot_routes.inc'] else root/name
        assert sha(path)==value,name
def symbols(path):
    return {s[3]:(int(s[0],16),int(s[1],16)) for line in subprocess.check_output(['avr-nm','-S',path],text=True).splitlines() if len(s:=line.split())==4}
def timing(cases):
    ticks=sorted(c[4] for c in cases)
    return {'cases':len(cases),'reached':sum(c[3] for c in cases),'timeouts':sum(not c[3] for c in cases),
            'mean_ticks':sum(ticks)/len(ticks),'total_ticks':sum(ticks),'p95_ticks':ticks[int(len(ticks)*.95)],
            'p99_ticks':ticks[int(len(ticks)*.99)],'left_shelf_timeouts':sum(not c[3] and c[1]==13 for c in cases)}

rom=root/'default/JUMPNBMP.UZE';digest=sha(rom)
assert json.loads((root/'official-rom.json').read_text())['build']==69
assert all(sha(root/'default'/name)==digest for name in ['JumpnBump.uze','JumpnBump-uzenet.uze'])
old_rom=base/'bot-nav69-reference68/JUMPNBMP.UZE'
previous=json.loads((root/'tests/bot_water_recovery_measurement.json').read_text())
assert previous['build']==68 and previous['rom_sha256']==sha(old_rom)
assert rom.read_bytes()[121*512:]==old_rom.read_bytes()[121*512:]
for name in ['jnb_bot.S','jnb_bot_nav.S','jnb_bot_nav_ref.inc']:
    assert sha(root/'gameplay'/name)==sha(base/'bot-nav69-reference68'/name)
old_symbols=symbols(base/'bot-nav69-reference68/JumpnBump.elf');new_symbols=symbols(root/'default/JumpnBump.elf');allowed=set()
for name in ['jnb_nav_points','jnb_nav_edges','jnb_nav_routes','jnb_release_metadata']:
    assert old_symbols[name]==new_symbols[name]
    at,size=new_symbols[name];allowed.update(range(at+(16 if name=='jnb_release_metadata' else 0),at+size))
a=old_rom.read_bytes()[512:512+61436];b=rom.read_bytes()[512:512+61436]
changed=[i for i,(x,y) in enumerate(zip(a,b)) if x!=y]
assert len(a)==len(b)==61436 and set(changed)<=allowed
graph=json.loads((root/'gameplay/BOT_ROUTES_BASELINE.json').read_text());old_graph=read('bot-nav69-reference68/BOT_ROUTES_BASELINE.json')
assert len(graph['nodes'])==len(old_graph['nodes'])==28
for i,(old,new) in enumerate(zip(old_graph['nodes'],graph['nodes'])):assert new==(dict(old,x=4) if i==13 else old)
assert len(graph['edges'])==102 and graph['alternate_routes']==343 and graph['data_bytes']==463 and graph['probe_cases']==4704
assert graph['alternate_cost_policy']==old_graph['alternate_cost_policy']
for group in ['generator_inputs_sha256','generated_sha256']:
    for name,value in graph[group].items():assert sha(root/name)==value,name
subprocess.run(['python3',root/'tests/validate_bot_routes.py',root/'default/JumpnBump.elf'],check=True)
before_names=['bot-nav68-final','bot-nav68-fresh-final','bot-nav69-fresh68'];after_names=['bot-nav69-shelf','bot-nav69-fresh']
before=[read(name+'/results.json') for name in before_names];after=[read(name+'/results.json') for name in after_names]
for data in before+after:
    assert data['passed'] and data['fixture_sha256']==sha(root/'tests/bot_nav_fixture_points.h')
    sources(data,reference68=data in before)
assert before[-1]['reference_directory']=='tests/build/bot-nav69-reference68'
old_cases=sum([read(name+'/cases.json') for name in before_names],[]);new_cases=sum([read(name+'/cases.json') for name in after_names],[])
assert len(old_cases)==len(new_cases)==23520 and all(a[:3]==b[:3] for a,b in zip(old_cases,new_cases))
assert sum(c[3] for c in old_cases)==23421 and sum(c[3] for c in new_cases)==23432
assert sum(c[4] for c in old_cases)==7958336 and sum(c[4] for c in new_cases)==7930742
recovered=sum(not a[3] and bool(b[3]) for a,b in zip(old_cases,new_cases));regressed=sum(bool(a[3]) and not b[3] for a,b in zip(old_cases,new_cases))
assert (recovered,regressed)==(36,25)
walk=read('bot-nav69-walk/results.json');assert walk['passed'] and walk['deterministic_replay'] and walk['cases']==1568 and walk['reached']==1563
assert read('bot-nav69-walk/cases.json')==new_cases[:1568];sources(walk)
unit=read('bot-nav69-unit/results.json');assert unit['passed'] and unit['cases']==330816;sources(unit)
budget_before=read('bot-nav69-wet-budget68/results.json');budget_after=read('bot-nav69-wet-budget/results.json')
for data in [budget_before,budget_after]:
    assert data['passed'] and data['cases']==49152;sources(data)
    assert all(phase['scenes']==16384 for phase in data['phases'].values())
assert budget_before['phases']['wet_walking']['combined_peak_cycles']==budget_after['phases']['wet_walking']['combined_peak_cycles']==13516
assert budget_before['phases']['cold']['combined_peak_cycles']==12274 and budget_after['phases']['cold']['combined_peak_cycles']==13178
checks={name:read('bot-nav69-'+name+'/results.json') for name in ['host','local','client']};cuex=checks['host']['cuex']
for data in [graph,*before,*after,walk,unit,budget_before,budget_after,*checks.values()]:
    assert data['cuex']['uses_current_checkout']
    assert all(cuex['source_sha256'][name]==value for name,value in data['cuex']['source_sha256'].items())
for name,value in cuex['source_sha256'].items():assert sha(Path(cuex['source_path'])/name)==value,name
for name,data in checks.items():
    assert data['passed'] and data['complete'] and data['build']==69 and data['rom_sha256']==digest
    assert data['attempts']==(20000 if name=='host' else 2000) and data['pixel_oracle_attempts']==data['attempts']
    assert not any(data[key] for key in ['late','invalid_load_attempts','blocked_raster_entries','network_pump_blocked_rasters'])
    assert data['network_pump_calls']==data['network_pump_restore_checks'] and data['profiled_stack_headroom']>0
assert checks['local']['simulation_budget']['maximum_bot_slots']==3 and checks['local']['simulation_budget']['input_calls']==2000
assert checks['host']['simulation_budget']['maximum_bot_slots']==0
assert checks['client']['simulation_budget']['input_calls']==checks['client']['simulation_budget']['physics_calls']==0
assert checks['client']['butterfly_drawn_updates']>500
delivery=checks['client']['network_delivery_audit'];assert delivery['offered_records']==delivery['accepted_after_drain'] and not delivery['peer_queue_bytes_after_drain']
for name in ['motion-browser.json','respawn-browser.json']:
    data=read(name);assert data['passed'] and data['rom_sha256']==digest
audit=read('assembly69-audit/results.json')
assert audit['passed'] and audit['candidate_rom_sha256']==digest and audit['linked_objects']==43
assert not audit['production_c_compile_commands'] and audit['untuned_import_flash_byte_identical_to_build54']
private=read('kernel69-private-audit.json');assert private['passed'] and private['rom_sha256']==digest and not private['uses_shared_kernel_sources']
size=subprocess.check_output(['avr-size',root/'default/JumpnBump.elf'],text=True).splitlines()[-1].split()
assert (int(size[0])+int(size[1]),int(size[1])+int(size[2]))==(61436,3871)
build=(base/'assembly69-build.log').read_text()
for text in ['PASS source-row alignment:','PASS memory:','Mode 18 linked CALL timing validation: PASS','PASS linked bot routes:','PASS mixed-choice route cost bound:']:assert text in build
names=['gameplay/jnb_bot_waypoints.json','gameplay/BOT_ROUTES_BASELINE.json','gameplay/jnb_bot_routes.inc','gameplay/jnb_bot_routes.h',
       'gameplay/jnb_bot_nav.S','gameplay/jnb_bot.S','tools/build_bot_routes.py','tests/bot_nav_fixture_points.h',
       'tests/run_avr_bot_routes.py','tests/run_avr_bot_water_budget.py','tests/validate_bot_routes.py',
       'tools/summarize_bot_left_shelf.py','assembly/BASELINE.json','official-rom.json']
report={
    'build':69,'published':False,'public_build':62,'rom_sha256':digest,
    'change':'Move anchor 13 from (24,112) to (32,112), toward the right side of the left shelf; regenerate physics-probed actions/routes while retaining fixed benchmark starts and targets.',
    'waypoints':28,'directed_edges':102,'alternate_choices':343,'routing_data_bytes':463,'physics_probe_cases':4704,'unit_cases':330816,
    'estimated_graph_cost_ratio_limit':1.5,'mixed_choice_cost_bound_checked_pairs':784,
    'primary_two_seeds':{'cases':1568,'reached_before':1562,'reached_after':1563,'timeouts_before':6,'timeouts_after':5},
    'existing_twenty_six_seeds':{'before':timing(old_cases[:20384]),'after':timing(new_cases[:20384])},
    'fresh_four_seeds':{'seeds':after[-1]['seeds'],'before':timing(old_cases[20384:]),'after':timing(new_cases[20384:])},
    'combined':{'before':timing(old_cases),'after':timing(new_cases),'recovered_routes':recovered,'new_timeouts':regressed,
                'net_additional_completions':11,'percent_fewer_timeouts':100*11/99,'mean_percent_fewer_ticks':100*(7958336-7930742)/7958336},
    'navigation_scope':'30 seeds, all fixed 28x28 physical platform pairs, 1800-tick cap retained in means/percentiles. Four fresh seeds follow the change. Some individual outcomes regress; this is not a combat-quality or exhaustive navigation guarantee.',
    'deterministic_original_seed_replay':True,
    'simultaneous_decision_timing':{'scenes_per_build':49152,'before':budget_before['phases'],'after':budget_after['phases'],
                                   'worst_after_ms':13516*1000/28636360,'scope':budget_after['scope'],
                                   'limitation':'Headless without interrupts, outside renderer timing. Cold peak increases with changed data-dependent paths; the worst measured wet-walking phase stays 13516 cycles.'},
    'standard_headless_simulation_before':before[-1]['simulation_budget'],'standard_headless_simulation_after':walk['simulation_budget'],
    'render_updates':24000,'render_misses':0,
    'render_checks':{name:{key:data[key] for key in ['attempts','minimum_margin_cycles','profiled_stack_bytes','profiled_stack_headroom','simulation_budget','butterfly_drawn_updates']} for name,data in checks.items()},
    'render_scope':'Maximum 36-tile host/local load and mixed client. Local executes three bots; host peer occupies four human slots; client receives authoritative worlds without local physics. Emulated deadlines, not displayed FPS or hardware certification.',
    'client_delivery':delivery,'browser_motion_and_respawn_passed':True,'flash_bytes':61436,'flash_free_bytes':4,'static_sram_bytes':3871,
    'new_persistent_sram_bytes':0,'native_link_objects':43,'machine_instructions_and_other_flash_data_unchanged':True,
    'changed_flash_bytes_in_navigation_and_build_metadata':len(changed),'sd_audio_bundle_unchanged':True,'spi_and_raster_instructions_unchanged':True,
    'private_kernel_uses_shared_sources':False,
    'limitations':['88 of 23520 trials still time out.','36 former failures recover and 25 previously completed trials regress.',
                   'Cold simultaneous-decision combined peak increases from 12274 to 13178 cycles; no rendering-speed gain is claimed.',
                   'No true line-of-sight model yet.','Four application flash bytes remain.',
                   'No real internet startup/late-join validation; existing E1 startup issue remains outside this change.'],
    'source_sha256':{name:sha(root/name) for name in names},'cuex':cuex,
}
(root/'tests/bot_left_shelf_measurement.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({key:value for key,value in report.items() if key not in ['source_sha256','cuex','render_checks']},indent=2))
