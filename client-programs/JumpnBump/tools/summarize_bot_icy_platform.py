"""Verify build-67 waypoint placement, unchanged code and movement outcomes."""
from pathlib import Path
import hashlib
import json
import subprocess

root = Path(__file__).resolve().parents[1]
base = root / 'tests/build'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read(name):
    return json.loads((base / name).read_text())


def sources(data, reference66=False):
    for name, value in data['source_sha256'].items():
        path = base/'bot-nav67-reference66/jnb_bot_routes.inc' if reference66 and name=='gameplay/jnb_bot_routes.inc' else root/name
        assert sha(path) == value, name


def symbols(path):
    return {s[3]: (int(s[0], 16), int(s[1], 16))
            for line in subprocess.check_output(['avr-nm', '-S', path], text=True).splitlines()
            if len(s := line.split()) == 4}


def timing(cases):
    ticks = sorted(case[4] for case in cases)
    return {'cases': len(cases), 'reached': sum(case[3] for case in cases),
            'timeouts': sum(not case[3] for case in cases), 'mean_ticks': sum(ticks)/len(ticks),
            'total_ticks': sum(ticks), 'p95_ticks': ticks[int(len(ticks)*.95)],
            'p99_ticks': ticks[int(len(ticks)*.99)]}


rom = root / 'default/JUMPNBMP.UZE'
digest = sha(rom)
assert json.loads((root / 'official-rom.json').read_text())['build'] == 67
assert all(sha(root/'default'/name)==digest for name in ['JumpnBump.uze','JumpnBump-uzenet.uze'])
old_rom = base/'bot-nav67-reference66/JUMPNBMP.UZE'
previous = json.loads((root/'tests/bot_route_cost_measurement.json').read_text())
assert previous['build']==66 and previous['rom_sha256']==sha(old_rom)
assert rom.read_bytes()[121*512:]==old_rom.read_bytes()[121*512:]
for name in ['jnb_bot.S','jnb_bot_nav.S','jnb_bot_nav_ref.inc']:
    assert sha(root/'gameplay'/name)==sha(base/'bot-nav67-reference66'/name)
old_symbols=symbols(base/'bot-nav67-reference66/JumpnBump.elf')
new_symbols=symbols(root/'default/JumpnBump.elf');allowed=set()
for name in ['jnb_nav_points','jnb_nav_edges','jnb_nav_routes','jnb_release_metadata']:
    assert old_symbols[name]==new_symbols[name]
    at,size=new_symbols[name]
    allowed.update(range(at+(16 if name=='jnb_release_metadata' else 0),at+size))
a=old_rom.read_bytes()[512:512+61434];b=rom.read_bytes()[512:512+61434]
changed=[i for i,(x,y) in enumerate(zip(a,b)) if x!=y]
assert len(a)==len(b)==61434 and set(changed)<=allowed
graph=json.loads((root/'gameplay/BOT_ROUTES_BASELINE.json').read_text())
old_graph=read('bot-nav67-reference66/BOT_ROUTES_BASELINE.json')
assert len(graph['nodes'])==len(old_graph['nodes'])==28
for i,(old,new) in enumerate(zip(old_graph['nodes'],graph['nodes'])):
    assert new==(dict(old,x=26) if i==16 else old)
assert len(graph['edges'])==99 and graph['alternate_routes']==341 and graph['data_bytes']==463
assert graph['probe_cases']==4704 and graph['alternate_cost_policy']==old_graph['alternate_cost_policy']
for group in ['generator_inputs_sha256','generated_sha256']:
    for name,value in graph[group].items():assert sha(root/name)==value,name
subprocess.run(['python3',root/'tests/validate_bot_routes.py',root/'default/JumpnBump.elf'],check=True)
before_names=['bot-nav66-cap150','bot-nav66-fresh','bot-nav67-fresh66']
after_names=['bot-nav67-point16','bot-nav67-fresh']
before=[read(name+'/results.json') for name in before_names]
after=[read(name+'/results.json') for name in after_names]
fixture=root/'tests/bot_nav_fixture_points.h'
for data in before+after:
    assert data['passed'] and data['fixture_sha256']==sha(fixture)
    sources(data,reference66=data in before)
assert before[-1]['reference_directory']=='tests/build/bot-nav67-reference66'
old_cases=sum([read(name+'/cases.json') for name in before_names],[])
new_cases=sum([read(name+'/cases.json') for name in after_names],[])
assert len(old_cases)==len(new_cases)==17248
assert all(x[:3]==y[:3] for x,y in zip(old_cases,new_cases))
assert sum(x[3] for x in old_cases)==17129 and sum(x[3] for x in new_cases)==17166
assert sum(x[4] for x in old_cases)==5775663 and sum(x[4] for x in new_cases)==5800995
recovered=sum(bool(y[3]) and not x[3] for x,y in zip(old_cases,new_cases))
regressed=sum(bool(x[3]) and not y[3] for x,y in zip(old_cases,new_cases))
assert (recovered,regressed)==(106,69)
walk=read('bot-nav67-walk/results.json')
assert walk['passed'] and walk['deterministic_replay'] and walk['cases']==1568 and walk['reached']==1562
assert read('bot-nav67-walk/cases.json')==new_cases[:1568]
sources(walk)
unit=read('bot-nav67-unit/results.json');assert unit['passed'] and unit['cases']==265280
sources(unit)
experiments={}
for kind in ['height','below']:
    data=read('bot-nav67-'+kind+'/results.json')
    folder=base/'bot-nav67-rejected'/kind
    for name in ['jnb_bot.S','jnb_bot_nav.S','jnb_bot_routes.inc']:
        assert sha(folder/name)==data['source_sha256']['gameplay/'+name]
    experiments[kind]={'cases':data['cases'],'reached':data['reached'],
                       'selected':False,'sources':folder.relative_to(root).as_posix()}
checks={name:read('bot-nav67-'+name+'/results.json') for name in ['host','local','client']}
cuex=checks['host']['cuex']
for data in [graph,*before,*after,walk,unit,*checks.values()]:
    assert data['cuex']['uses_current_checkout']
    assert all(cuex['source_sha256'][name]==value for name,value in data['cuex']['source_sha256'].items())
for name,value in cuex['source_sha256'].items():assert sha(Path(cuex['source_path'])/name)==value,name
for name,data in checks.items():
    assert data['passed'] and data['complete'] and data['build']==67 and data['rom_sha256']==digest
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
audit=read('assembly67-audit/results.json')
assert audit['passed'] and audit['candidate_rom_sha256']==digest and audit['linked_objects']==43
assert not audit['production_c_compile_commands'] and audit['untuned_import_flash_byte_identical_to_build54']
private=read('kernel67-private-audit.json')
assert private['passed'] and private['rom_sha256']==digest and not private['uses_shared_kernel_sources']
size=subprocess.check_output(['avr-size',root/'default/JumpnBump.elf'],text=True).splitlines()[-1].split()
assert (int(size[0])+int(size[1]),int(size[1])+int(size[2]))==(61434,3871)
build=(base/'assembly67-build.log').read_text()
for text in ['PASS source-row alignment:','PASS memory:','Mode 18 linked CALL timing validation: PASS',
             'PASS linked bot routes:','PASS mixed-choice route cost bound:']:assert text in build
names=['gameplay/jnb_bot_waypoints.json','gameplay/BOT_ROUTES_BASELINE.json','gameplay/jnb_bot_routes.inc',
       'gameplay/jnb_bot_routes.h','gameplay/jnb_bot_nav.S','gameplay/jnb_bot.S','tools/build_bot_routes.py',
       'tests/avr_bot_route_walk.c','tests/bot_nav_fixture_points.h','tests/run_avr_bot_routes.py',
       'tests/validate_bot_routes.py','tools/summarize_bot_icy_platform.py','assembly/BASELINE.json','official-rom.json']
report={
    'build':67,'published':False,'public_build':62,'rom_sha256':digest,
    'change':'Move anchor 16 eight pixels right, from (200,128) to (208,128), and regenerate physics-probed actions/routes. Retain build-66 assembly policy and fixed physical benchmark starts/targets.',
    'waypoints':28,'directed_edges':99,'routing_data_bytes':463,'alternate_choices':341,
    'estimated_graph_cost_ratio_limit':1.5,'mixed_choice_cost_bound_checked_pairs':784,
    'physics_probe_cases':4704,'unit_cases':265280,
    'primary_two_seeds':{'cases':1568,'reached_before':1550,'reached_after':1562,'timeouts_before':18,'timeouts_after':6},
    'expanded_eighteen_seeds':{'before':timing(old_cases[:14112]),'after':timing(new_cases[:14112])},
    'fresh_four_seeds':{'seeds':after[-1]['seeds'],'before':timing(old_cases[14112:]),'after':timing(new_cases[14112:])},
    'combined':{'before':timing(old_cases),'after':timing(new_cases),'recovered_routes':recovered,'new_timeouts':regressed,
                'net_additional_completions':37,'percent_fewer_timeouts':100*37/119,
                'mean_percent_more_ticks':100*(5800995-5775663)/5775663},
    'navigation_scope':'All 28x28 fixed physical platform pairs over 22 seeds, 1800-tick limit. Capped timeouts retain 1800 ticks in means/percentiles. Four fresh seeds follow the adjustment. Completion improves but mean and p95 ticks rise slightly and some individual routes regress. Not a combat-quality or exhaustive navigation guarantee.',
    'rejected_height_policies':experiments,'deterministic_original_seed_replay':True,
    'headless_simulation_before':before[-1]['simulation_budget'],'headless_simulation_after':walk['simulation_budget'],
    'headless_scope':'One human plus three fresh bot decisions and four-player physics/pair collisions, without interrupts; separate from rendering.',
    'render_updates':24000,'render_misses':0,
    'render_checks':{name:{key:data[key] for key in ['attempts','minimum_margin_cycles','profiled_stack_bytes',
                    'profiled_stack_headroom','simulation_budget','butterfly_drawn_updates']} for name,data in checks.items()},
    'render_scope':'Maximum 36-tile host/local load and mixed client. Local executes three bots; host peer occupies four human slots; client receives authoritative worlds without local physics. Emulated deadlines, not displayed FPS or hardware certification.',
    'client_delivery':delivery,'browser_motion_and_respawn_passed':True,
    'flash_bytes':61434,'flash_free_bytes':6,'static_sram_bytes':3871,'new_persistent_sram_bytes':0,'native_link_objects':43,
    'machine_instructions_and_other_flash_data_unchanged':True,
    'changed_flash_bytes_in_navigation_and_build_metadata':len(changed),
    'sd_audio_bundle_unchanged':True,'spi_and_raster_instructions_unchanged':True,'private_kernel_uses_shared_sources':False,
    'limitations':['82 of 17248 trials still time out.','106 failures recover and 69 previously successful trials regress.',
                   'Mean capped ticks increase about 0.44%; p95 rises from 975 to 982.',
                   'No true line-of-sight model yet.','Six application flash bytes remain.',
                   'No real internet startup/late-join validation; existing E1 startup issue remains outside this change.'],
    'source_sha256':{name:sha(root/name) for name in names},'cuex':cuex,
}
(root/'tests/bot_icy_platform_measurement.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({key:value for key,value in report.items() if key not in ['source_sha256','cuex','render_checks']},indent=2))
