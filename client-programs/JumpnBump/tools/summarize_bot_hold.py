"""Verify build-71 bot bookkeeping costs, functional equivalence and release checks."""
from pathlib import Path
import hashlib,json,subprocess,tempfile
root=Path(__file__).resolve().parents[1];base=root/'tests/build';reference=base/'bot-nav71-reference70'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def read(name):return json.loads((base/name).read_text())
def sources(data):
    for name,digest in data['source_sha256'].items():assert sha(root/name)==digest,name
def symbols(path):
    return {s[3]:(int(s[0],16),int(s[1],16)) for line in subprocess.check_output(['avr-nm','-S',path],text=True).splitlines() if len(s:=line.split())==4}
def binary(elf):
    with tempfile.TemporaryDirectory(prefix='jnb-hold-verify-') as tmp:
        p=Path(tmp)/'flash.bin';subprocess.run(['avr-objcopy','-O','binary','-R','.eeprom',elf,p],check=True);return p.read_bytes()
rom=root/'default/JUMPNBMP.UZE';digest=sha(rom)
assert json.loads((root/'official-rom.json').read_text())['build']==71
assert all(sha(root/'default'/name)==digest for name in ['JumpnBump.uze','JumpnBump-uzenet.uze'])
previous=json.loads((root/'tests/bot_nearest_measurement.json').read_text());assert previous['build']==70 and previous['rom_sha256']==sha(reference/'JUMPNBMP.UZE')
before_rom=(reference/'JUMPNBMP.UZE').read_bytes();after_rom=rom.read_bytes();assert before_rom[121*512:]==after_rom[121*512:]
for name in ['jnb_bot_nav_ref.inc','jnb_bot_routes.inc','jnb_bot_routes.h','BOT_ROUTES_BASELINE.json','jnb_bot_waypoints.json']:
    assert sha(root/'gameplay'/name)==sha(reference/name),name
assert sha(root/'assembly/BASELINE.json')==sha(reference/'BASELINE.json')
for name,value in previous['source_sha256'].items():
    if name not in ['gameplay/jnb_bot.S','gameplay/jnb_bot_nav.S','official-rom.json']:assert sha(root/name)==value,name
old_elf=reference/'JumpnBump.elf';elf=root/'default/JumpnBump.elf';old_symbols=symbols(old_elf);new_symbols=symbols(elf)
a=binary(old_elf);b=binary(elf);assert len(a)==61436 and len(b)==61422
assert before_rom[512:512+len(a)]==a and after_rom[512:512+len(b)]==b
for name in ['jnb_nav_points','jnb_nav_edges','jnb_nav_routes','JnbBotRandom']:
    at,size=old_symbols[name];new_at,new_size=new_symbols[name];assert size==new_size and a[at:at+size]==b[new_at:new_at+new_size],name
assert old_symbols['JnbBotHold'][1]-new_symbols['JnbBotHold'][1]==8
assert old_symbols['JnbBotInput'][1]-new_symbols['JnbBotInput'][1]==4
# The nav player helper has no global size; check its exact source edit.
old_nav=(reference/'jnb_bot_nav.S').read_text();new_nav=(root/'gameplay/jnb_bot_nav.S').read_text()
old_helper=old_nav.split('.Lnav_player:\n',1)[1].split('.Lnav_point:',1)[0]
new_helper=new_nav.split('.Lnav_player:\n',1)[1].split('.Lnav_point:',1)[0]
def instructions(s):return [line.strip() for line in s.splitlines() if line.strip() and not line.strip().startswith('/*')]
assert instructions(new_helper)==[line for line in instructions(old_helper) if line!='clr r1']
assert 3*14<256 and 3*19<256  # driver/helper contract: valid slots only, both player layouts
holds={name:read(name+'/results.json') for name in ['bot-nav71-hold','bot-nav71-hold-audio0-nav1','bot-nav71-hold-audio1-nav0','bot-nav71-hold-audio0-nav0']}
assert {(data['audio_layout'],data['navigation']) for data in holds.values()}=={(0,0),(0,1),(1,0),(1,1)}
for data in holds.values():
    assert data['passed'] and data['cases']==131072;sources(data)
    assert data['savings']['minimum_cycles']==0 and data['savings']['maximum_cycles']==9
    assert {int(k) for k,v in data['savings']['histogram'].items() if v}=={0,7,9}
hold=holds['bot-nav71-hold'];test_elf=base/'bot-nav71-hold/test.elf';test_symbols=symbols(test_elf);test_flash=binary(test_elf)
for label,flash,table in [('Before',a,old_symbols),('After',b,new_symbols)]:
    at,size=table['JnbBotHold'];test_at,test_size=test_symbols['Hold'+label]
    assert size==test_size and flash[at:at+size]==test_flash[test_at:test_at+size]
unit=read('bot-nav71-unit/results.json');walk=read('bot-nav71-walk/results.json')
assert unit['passed'] and unit['cases']==330816 and walk['passed'] and walk['cases']==23520
assert walk['fixture_sha256']==sha(root/'tests/bot_nav_fixture_points.h')
for data in [unit,walk]:sources(data)
old_cases=read('bot-nav70-walk/cases.json');new_cases=read('bot-nav71-walk/cases.json')
assert len(old_cases)==len(new_cases)==23520 and all(x[:5]+x[6:]==y[:5]+y[6:] for x,y in zip(old_cases,new_cases))
assert walk['reached']==23432 and sum(not x[3] for x in new_cases)==88
budget_before=read('bot-nav71-wet-budget70/results.json');budget_after=read('bot-nav71-wet-budget/results.json')
for data in [budget_before,budget_after]:assert data['passed'] and data['cases']==49152;sources(data)
assert budget_before['phases']==read('bot-nav70-wet-budget/results.json')['phases']
assert [data['combined_peak_cycles'] for data in budget_before['phases'].values()]==[13026,13357,8681]
assert [data['combined_peak_cycles'] for data in budget_after['phases'].values()]==[12993,13323,8651]
checks={name:read('bot-nav71-'+name+'/results.json') for name in ['host','local','client']};cuex=checks['host']['cuex']
for data in [*holds.values(),unit,walk,budget_before,budget_after,*checks.values()]:
    assert data['cuex']['uses_current_checkout']
    assert all(cuex['source_sha256'][name]==value for name,value in data['cuex']['source_sha256'].items())
for name,value in cuex['source_sha256'].items():assert sha(Path(cuex['source_path'])/name)==value,name
for name,data in checks.items():
    assert data['passed'] and data['complete'] and data['build']==71 and data['rom_sha256']==digest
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
audit=read('assembly71-audit/results.json');assert audit['passed'] and audit['candidate_rom_sha256']==digest and audit['linked_objects']==43
assert not audit['production_c_compile_commands'] and audit['untuned_import_flash_byte_identical_to_build54']
private=read('kernel71-private-audit.json');assert private['passed'] and private['rom_sha256']==digest and not private['uses_shared_kernel_sources']
assert sha(root/'kernel/spiram.s')=='785d9a4654b424faae7ac7af702f577aac16938143d827b3126398dcbb01a42b'
size=subprocess.check_output(['avr-size',elf],text=True).splitlines()[-1].split();assert (int(size[0])+int(size[1]),int(size[1])+int(size[2]))==(61422,3871)
build=(base/'assembly71-build.log').read_text()
for text in ['PASS source-row alignment:','PASS memory:','Mode 18 linked CALL timing validation: PASS','PASS linked bot routes:','PASS mixed-choice route cost bound:']:assert text in build
subprocess.run(['python3',root/'tests/validate_bot_routes.py',elf],check=True)
names=['gameplay/jnb_bot_nav.S','gameplay/jnb_bot.S','gameplay/jnb_bot_routes.inc','gameplay/jnb_bot_nav_ref.inc','gameplay/jnb_core_abi.h',
       'tests/avr_bot_hold_budget.c','tests/run_avr_bot_hold_budget.py','tools/summarize_bot_hold.py',
       'tests/run_avr_bot_routes.py','tests/run_avr_bot_water_budget.py','tests/bot_nav_fixture_points.h','assembly/BASELINE.json','official-rom.json']
report={
    'build':71,'published':False,'public_build':62,'rom_sha256':digest,
    'change':'Use sequential scratch-X pointers instead of saving Y in JnbBotHold, retain its initial state byte, and simplify player pointer setup in the driver/helper using valid-slot multiplication bounds.',
    'hold_comparison_cases':524288,'hold_variants':{name:{key:data[key] for key in ['audio_layout','navigation','cases','before','after','savings']} for name,data in holds.items()},
    'hold_timing_scope':hold['scope'],'hold_saved_cycles_live_enabled':{'minimum':7,'maximum':9},'hold_disabled_cost_unchanged':True,
    'hold_saved_stack_bytes_per_call':2,'measured_hold_instructions_match_production':True,
    'unit_cases':330816,'navigation_trials':23520,'navigation_seeds':walk['seeds'],'navigation_behavior_and_trace_hashes_identical':True,
    'navigation_reached':23432,'navigation_timeouts':88,
    'navigation_scope':'All fixed 28x28 physical platform pairs for 30 retained seeds, 1800 ticks per trial. Compare success, ticks, decision count, trace hash, final state and physics timing; only AI timing changes.',
    'simultaneous_decision_timing':{'scenes_per_build':49152,'before':budget_before['phases'],'after':budget_after['phases'],
                                   'worst_saved_cycles':34,'worst_percent_fewer_cycles':100*34/13357,'worst_after_ms':13323*1000/28636360,'scope':budget_after['scope']},
    'standard_headless_simulation_after':walk['simulation_budget'],'render_updates':24000,'render_misses':0,
    'render_checks':{name:{key:data[key] for key in ['attempts','minimum_margin_cycles','profiled_stack_bytes','profiled_stack_headroom','simulation_budget','butterfly_drawn_updates']} for name,data in checks.items()},
    'render_scope':'Maximum 36-tile host/local load and mixed client. Local executes three bots; host peer occupies four human slots; client receives authoritative worlds without local physics. Emulated deadlines, not displayed FPS or hardware certification.',
    'client_delivery':delivery,'browser_motion_and_respawn_passed':True,'flash_bytes':61422,'flash_saved_bytes':14,'flash_free_bytes':18,'static_sram_bytes':3871,
    'flash_savings_by_routine':{'JnbBotHold':8,'JnbBotInput':4,'nav_player_helper':2},'new_persistent_sram_bytes':0,'native_link_objects':43,
    'routing_and_prng_unchanged':True,'sd_audio_bundle_unchanged':True,'hardware_safe_spi_bulk_source_unchanged':True,
    'limitations':['Worst measured input/physics reduction is small: 34 cycles, about 0.25%.',
                   '88 of 23520 navigation trials still time out; behavior is intentionally unchanged.',
                   'Headless input/physics timing excludes interrupts and rendering; no displayed FPS or real-hardware speed claim.',
                   'Two fewer stack bytes in Hold do not imply a lower whole-game stack peak.',
                   'Player-pointer multiplication assumes the documented valid slots 0..3.',
                   'No real internet startup/late-join validation; existing E1 startup issue remains outside this change.'],
    'source_sha256':{name:sha(root/name) for name in names},'cuex':cuex,
}
(root/'tests/bot_hold_measurement.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({key:value for key,value in report.items() if key not in ['source_sha256','cuex','render_checks']},indent=2))
