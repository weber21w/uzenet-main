"""Verify build-70 nearest-search speedup, unchanged behavior and full-ROM checks."""
from pathlib import Path
import hashlib,json,subprocess,tempfile
root=Path(__file__).resolve().parents[1];base=root/'tests/build';reference=base/'bot-nav70-reference69'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def read(name):return json.loads((base/name).read_text())
def sources(data):
    for name,digest in data['source_sha256'].items():assert sha(root/name)==digest,name
def symbols(path):
    return {s[3]:(int(s[0],16),int(s[1],16)) for line in subprocess.check_output(['avr-nm','-S',path],text=True).splitlines() if len(s:=line.split())==4}
def binary(elf):
    with tempfile.TemporaryDirectory(prefix='jnb-nearest-verify-') as tmp:
        p=Path(tmp)/'flash.bin';subprocess.run(['avr-objcopy','-O','binary','-R','.eeprom',elf,p],check=True);return p.read_bytes()
rom=root/'default/JUMPNBMP.UZE';digest=sha(rom)
assert json.loads((root/'official-rom.json').read_text())['build']==70
assert all(sha(root/'default'/name)==digest for name in ['JumpnBump.uze','JumpnBump-uzenet.uze'])
previous=json.loads((root/'tests/bot_left_shelf_measurement.json').read_text());assert previous['build']==69 and previous['rom_sha256']==sha(reference/'JUMPNBMP.UZE')
before_rom=(reference/'JUMPNBMP.UZE').read_bytes();after_rom=rom.read_bytes();assert before_rom[121*512:]==after_rom[121*512:]
for name in ['jnb_bot.S','jnb_bot_nav_ref.inc','jnb_bot_routes.inc','jnb_bot_routes.h','BOT_ROUTES_BASELINE.json','jnb_bot_waypoints.json']:
    assert sha(root/'gameplay'/name)==sha(reference/name),name
assert sha(root/'assembly/BASELINE.json')==sha(reference/'BASELINE.json')
old_elf=reference/'JumpnBump.elf';elf=root/'default/JumpnBump.elf';old_symbols=symbols(old_elf);new_symbols=symbols(elf)
a=binary(old_elf);b=binary(elf);assert len(a)==len(b)==61436
allowed=set()
for name in ['JnbBotNearest','jnb_release_metadata']:
    assert old_symbols[name]==new_symbols[name],name
    at,size=new_symbols[name];allowed.update(range(at+(16 if name=='jnb_release_metadata' else 0),at+size))
changed=[i for i,(x,y) in enumerate(zip(a,b)) if x!=y];assert changed and set(changed)<=allowed
assert before_rom[512:512+len(a)]==a and after_rom[512:512+len(b)]==b
nearest=read('bot-nav70-nearest/results.json');unit=read('bot-nav70-unit/results.json');walk=read('bot-nav70-walk/results.json')
assert nearest['passed'] and nearest['cases']==65536 and unit['passed'] and unit['cases']==330816
assert walk['passed'] and walk['cases']==23520 and walk['fixture_sha256']==sha(root/'tests/bot_nav_fixture_points.h')
for data in [nearest,unit,walk]:sources(data)
test_elf=base/'bot-nav70-nearest/test.elf';test_symbols=symbols(test_elf);test_flash=binary(test_elf)
for label,flash,table in [('Before',a,old_symbols),('After',b,new_symbols)]:
    at,size=table['JnbBotNearest'];test_at,test_size=test_symbols['Nearest'+label]
    # The two initial LDI instructions contain the fixture-specific point address.
    assert size==test_size and flash[at+4:at+size]==test_flash[test_at+4:test_at+size]
at,size=test_symbols['jnb_nav_points'];prod_at,prod_size=new_symbols['jnb_nav_points'];assert size==prod_size and test_flash[at:at+size]==b[prod_at:prod_at+size]
assert nearest['savings']['maximum_cycles']==27 and nearest['savings']['minimum_cycles']==-1
assert nearest['savings']['slower_cases']==nearest['savings']['equal_cases']==256 and nearest['savings']['faster_cases']==65024
old_cases=sum([read(name+'/cases.json') for name in ['bot-nav69-shelf','bot-nav69-fresh']],[]);new_cases=read('bot-nav70-walk/cases.json')
assert len(old_cases)==len(new_cases)==23520
assert all(x[:5]+x[6:]==y[:5]+y[6:] for x,y in zip(old_cases,new_cases)),'Navigation or physics traces changed'
assert walk['reached']==23432 and sum(not x[3] for x in new_cases)==88
budget_before=read('bot-nav70-wet-budget69/results.json');budget_after=read('bot-nav70-wet-budget/results.json')
for data in [budget_before,budget_after]:assert data['passed'] and data['cases']==49152;sources(data)
assert budget_before['phases']==read('bot-nav69-wet-budget/results.json')['phases']
assert budget_before['phases']['cold']['combined_peak_cycles']==13178 and budget_after['phases']['cold']['combined_peak_cycles']==13026
assert budget_before['phases']['wet_walking']['combined_peak_cycles']==13516 and budget_after['phases']['wet_walking']['combined_peak_cycles']==13357
assert budget_before['phases']['wet_jumping']==budget_after['phases']['wet_jumping']
checks={name:read('bot-nav70-'+name+'/results.json') for name in ['host','local','client']};cuex=checks['host']['cuex']
for data in [nearest,unit,walk,budget_before,budget_after,*checks.values()]:
    assert data['cuex']['uses_current_checkout']
    assert all(cuex['source_sha256'][name]==value for name,value in data['cuex']['source_sha256'].items())
for name,value in cuex['source_sha256'].items():assert sha(Path(cuex['source_path'])/name)==value,name
for name,data in checks.items():
    assert data['passed'] and data['complete'] and data['build']==70 and data['rom_sha256']==digest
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
audit=read('assembly70-audit/results.json');assert audit['passed'] and audit['candidate_rom_sha256']==digest and audit['linked_objects']==43
assert not audit['production_c_compile_commands'] and audit['untuned_import_flash_byte_identical_to_build54']
private=read('kernel70-private-audit.json');assert private['passed'] and private['rom_sha256']==digest and not private['uses_shared_kernel_sources']
size=subprocess.check_output(['avr-size',elf],text=True).splitlines()[-1].split();assert (int(size[0])+int(size[1]),int(size[1])+int(size[2]))==(61436,3871)
build=(base/'assembly70-build.log').read_text()
for text in ['PASS source-row alignment:','PASS memory:','Mode 18 linked CALL timing validation: PASS','PASS linked bot routes:','PASS mixed-choice route cost bound:']:assert text in build
subprocess.run(['python3',root/'tests/validate_bot_routes.py',elf],check=True)
names=['gameplay/jnb_bot_nav.S','gameplay/jnb_bot.S','gameplay/jnb_bot_routes.inc','gameplay/jnb_bot_nav_ref.inc',
       'tests/avr_bot_nearest_budget.c','tests/run_avr_bot_nearest_budget.py','tools/summarize_bot_nearest.py',
       'tests/run_avr_bot_routes.py','tests/run_avr_bot_water_budget.py','tests/bot_nav_fixture_points.h','assembly/BASELINE.json','official-rom.json']
report={
    'build':70,'published':False,'public_build':62,'rom_sha256':digest,
    'change':'Count nearest-waypoint iterations down from 28, eliminating the per-iteration CPI; convert the retained best countdown to the original ID at return. Same function size, scores, first-match ties and navigation data.',
    'nearest_coordinate_cases':65536,'nearest_timing':{key:nearest[key] for key in ['before','after','savings','scope']},
    'nearest_mean_percent_fewer_cycles':100*(nearest['before']['mean_cycles']-nearest['after']['mean_cycles'])/nearest['before']['mean_cycles'],
    'measured_nearest_instructions_match_production':True,'unit_cases':330816,
    'navigation_trials':23520,'navigation_seeds':walk['seeds'],'navigation_behavior_and_trace_hashes_identical':True,
    'navigation_reached':23432,'navigation_timeouts':88,'navigation_scope':'All fixed 28x28 physical platform pairs for 30 retained seeds, 1800 ticks per trial. Compare success, ticks, decision count, trace hash, final state and physics timing; only AI timing changes.',
    'simultaneous_decision_timing':{'scenes_per_build':49152,'before':budget_before['phases'],'after':budget_after['phases'],
                                   'worst_saved_cycles':159,'worst_percent_fewer_cycles':100*159/13516,'worst_after_ms':13357*1000/28636360,'scope':budget_after['scope']},
    'standard_headless_simulation_after':walk['simulation_budget'],
    'render_updates':24000,'render_misses':0,
    'render_checks':{name:{key:data[key] for key in ['attempts','minimum_margin_cycles','profiled_stack_bytes','profiled_stack_headroom','simulation_budget','butterfly_drawn_updates']} for name,data in checks.items()},
    'render_scope':'Maximum 36-tile host/local load and mixed client. Local executes three bots; host peer occupies four human slots; client receives authoritative worlds without local physics. Emulated deadlines, not displayed FPS or hardware certification.',
    'client_delivery':delivery,'browser_motion_and_respawn_passed':True,'flash_bytes':61436,'flash_free_bytes':4,'static_sram_bytes':3871,
    'new_persistent_sram_bytes':0,'native_link_objects':43,'only_nearest_and_release_metadata_flash_changes':True,
    'changed_flash_bytes':len(changed),'routing_and_other_flash_unchanged':True,'sd_audio_bundle_unchanged':True,'spi_and_raster_instructions_unchanged':True,
    'limitations':['256 of 65536 coordinate pairs return the first zero-score waypoint one cycle slower; 256 are unchanged and 65024 are faster.',
                   '88 of 23520 navigation trials still time out; behavior is intentionally unchanged.',
                   'Headless input/physics timing excludes interrupts and rendering; no displayed FPS or real-hardware speed claim.',
                   'No true line-of-sight model yet.','Four application flash bytes remain.',
                   'No real internet startup/late-join validation; existing E1 startup issue remains outside this change.'],
    'source_sha256':{name:sha(root/name) for name in names},'cuex':cuex,
}
(root/'tests/bot_nearest_measurement.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({key:value for key,value in report.items() if key not in ['source_sha256','cuex','render_checks']},indent=2))
