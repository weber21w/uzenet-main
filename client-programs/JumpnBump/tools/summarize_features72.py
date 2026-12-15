"""Verify the build-72 menu/chat/bot release and its retained measurements."""
from pathlib import Path
import hashlib,json,subprocess,tempfile

root=Path(__file__).resolve().parents[1];base=root/'tests/build'
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def read(name):return json.loads((base/name).read_text())
def sources(data):
    for name,value in data.get('source_sha256',{}).items():assert sha(root/name)==value,name

rom=root/'default/JUMPNBMP.UZE';digest=sha(rom);elf=root/'default/JumpnBump.elf'
assert json.loads((root/'official-rom.json').read_text())['build']==72
assert all(sha(root/'default'/name)==digest for name in ['JumpnBump.uze','JumpnBump-uzenet.uze'])
reference=base/'features72-reference71'
assert rom.read_bytes()[121*512:]==(reference/'JUMPNBMP.UZE').read_bytes()[121*512:]
for name in ['jnb_bot_routes.inc']:
    assert sha(root/'gameplay'/name)==sha(reference/name),name
size=subprocess.check_output(['avr-size',elf],text=True).splitlines()[-1].split()
flash_bytes=int(size[0])+int(size[1]);sram_bytes=int(size[1])+int(size[2])
assert (flash_bytes,sram_bytes)==(61378,3876)
with tempfile.TemporaryDirectory(prefix='jnb-features72-proof-') as tmp:
    binary=Path(tmp)/'flash.bin';subprocess.run(['avr-objcopy','-O','binary','-R','.eeprom',elf,binary],check=True)
    assert rom.read_bytes()[512:512+flash_bytes]==binary.read_bytes()
    after=binary.read_bytes()
    subprocess.run(['avr-objcopy','-O','binary','-R','.eeprom',reference/'JumpnBump.elf',binary],check=True)
    before=binary.read_bytes()
def symbols(path):
    return {s[3]:(int(s[0],16),int(s[1],16)) for line in subprocess.check_output(['avr-nm','-S',path],text=True).splitlines() if len(s:=line.split())==4}
old_symbols=symbols(reference/'JumpnBump.elf');new_symbols=symbols(elf)
for name in ['jnb_nav_points','jnb_nav_edges','jnb_nav_routes','JnbBotRandom']:
    at,count=old_symbols[name];new_at,new_count=new_symbols[name]
    assert count==new_count and before[at:at+count]==after[new_at:new_at+new_count],name
subprocess.run(['python3',root/'tests/validate_source_row_alignment.py',elf],check=True)
subprocess.run(['python3',root/'tests/validate_bot_routes.py',elf],check=True)

unit=read('features72-bot-unit/results.json');ui=read('features72-ui-unit/results.json')
combat=read('features72-combat/results.json');leave=read('features72-leave-unit/results.json')
packed=read('material-row-aligned-byte-scratch-source-packed/results.json')
for data,count in [(unit,330816),(ui,280898),(leave,7),(packed,221185)]:
    assert data['passed'] and data['cases']==count;sources(data)
assert packed['packed_source'] and packed['production_sha256']==sha(root/'videoModeRcProAm/m18_blit.s')
assert combat['passed'];sources(combat)
assert combat['before']=={'cases':76452,'combat_hops_per_65536_seeds':32768,'countersteering_during_10912_active_intentions':8184}
assert combat['after']=={'cases':76452,'combat_hops_per_65536_seeds':16384,'countersteering_during_10912_active_intentions':0}
assert max(leave['clocks'])==212
endpoint=read('features72-endpoint/results.json')
assert endpoint['passed'] and endpoint['channel_zero_preserved_until_explicit_NEXT']
assert endpoint['shared_firmware_unchanged'] and not endpoint['joust_dropin_patch_required']
assert endpoint['test_sha256']==sha(root/'tools/check_chat_endpoint.py')
firmware=(root/'../../custom-firmware').resolve()
for name,value in endpoint['firmware_source_sha256'].items():assert sha(firmware/name)==value,name

names=['host','host-footer','local-footer','client','client-footer','client-chat','host-chat']
checks={name:read('features72-final-'+name+'/results.json') for name in names}
for name,data in checks.items():
    assert data['passed'] and data['complete'] and data['build']==72 and data['rom_sha256']==digest,name
    assert data['attempts']==(20000 if name=='host' else 2000) and data['pixel_oracle_attempts']==data['attempts']
    assert not any(data[key] for key in ['late','invalid_load_attempts','blocked_raster_entries','network_pump_blocked_rasters'])
    assert data['network_pump_calls']==data['network_pump_restore_checks'] and data['profiled_stack_headroom']>0
    assert data['minimum_margin_cycles']>0
assert sum(data['attempts'] for data in checks.values())==32000
assert checks['host']['coverage']['minimum_ram_tiles']==checks['host']['coverage']['maximum_ram_tiles']==36
assert checks['local-footer']['simulation_budget']['maximum_bot_slots']==3
assert checks['host']['simulation_budget']['maximum_bot_slots']==0
for name in ['client','client-footer','client-chat']:
    data=checks[name];assert data['simulation_budget']['input_calls']==data['simulation_budget']['physics_calls']==0
    delivery=data['network_delivery_audit']
    assert delivery['offered_records']==delivery['accepted_after_drain'] and not delivery['peer_queue_bytes_after_drain']
    assert data['butterfly_drawn_updates']>500
for name in ['client-chat','host-chat']:
    data=checks[name]
    assert (data['chat_bytes_consumed'],data['chat_chunk_acks'],data['chat_pages_displayed'])==(128,10,5)
    assert data['online_menu_neutral_input_checks']>=180
assert checks['host-chat']['host_physics_steps_during_menu']>=180
assert checks['client-chat']['host_physics_steps_during_menu']==0

cuex=checks['host']['cuex']
for data in [unit,ui,combat,leave,packed,*checks.values()]:
    assert data['cuex']['uses_current_checkout']
    assert all(cuex['source_sha256'][name]==value for name,value in data['cuex']['source_sha256'].items())
for name,value in cuex['source_sha256'].items():assert sha(Path(cuex['source_path'])/name)==value,name
for name in ['motion-browser.json','respawn-browser.json','features72-menu-browser.json']:
    data=read(name);assert data['passed'] and data['rom_sha256']==digest
audit=read('assembly72-audit/results.json')
assert audit['passed'] and audit['candidate_rom_sha256']==digest and audit['linked_objects']==45
assert not audit['production_c_compile_commands'] and not audit['production_link_lto']
assert audit['untuned_import_flash_byte_identical_to_build54']
private=read('kernel72-private-audit.json')
assert private['passed'] and private['rom_sha256']==digest and not private['uses_shared_kernel_sources']
assert sha(root/'kernel/spiram.s')=='785d9a4654b424faae7ac7af702f577aac16938143d827b3126398dcbb01a42b'
build=(base/'assembly72-build.log').read_text()
for marker in ['PASS source-row alignment:','PASS memory:','Mode 18 linked CALL timing validation: PASS','PASS linked bot routes:','PASS mixed-choice route cost bound:']:assert marker in build
files=['gameplay/jnb_ui.S','gameplay/jnb_leave.inc','gameplay/jnb_text.S','gameplay/jnb_bot_nav.S','gameplay/jnb_bot_nav_ref.inc',
       'assembly/game.s','assembly/support.s','assembly/production.mk','assembly/BASELINE.json','kernel/uzeboxVideoEngineCore.s',
       'videoModeRcProAm/m18_blit.s','data/net_font.inc','tools/build_transport.py','tools/run_render_deadline.py','tools/render_deadline.c',
       'tools/check_chat_endpoint.py','tools/check_menu.js','tools/summarize_features72.py','tests/run_avr_material_row.py',
       'tests/avr_material_row_abi.S','tests/validate_source_row_alignment.py','official-rom.json']
report={
    'build':72,'published':False,'public_build':62,'rom_sha256':digest,
    'features':{'bots':'Keep combat heading for a 16..31-tick intention; halve random combat hops. Waypoint graph and route jump flags unchanged.',
                'menu':'START opens BACK/QUIT; UP/DOWN select, B confirms, START returns. Local pause; online simulation continues with neutral local input. Consume held buttons on return.',
                'chat':'Incoming channel-zero text temporarily replaces 28 HUD cells. Pages last 180 fields; the menu takes priority and retains hidden chat. Restore scores afterward. Reception only, matching Joust.',
                'footer':'Draw or restore one of eight scanline rows per update; preserve two cached edge cells. No extra video scanlines or sprite RAM tiles.',
                'quit':'Bounded real UART cancel; wait for any in-flight request, keep successful warm session, reset after fault/refusal/timeout. Return to a fresh title/match.'},
    'unit_cases':{'bot_navigation':330816,'ui_chat_glyph_and_menu':280898,'packed_material_rows':221185,'combat_before':76452,'combat_after':76452,'leave_scenarios':7},
    'combat_comparison':{'before':combat['before'],'after':combat['after']},
    'chat_endpoint_preservation_passed':True,'firmware_patch_required':False,'leave_maximum_fields':212,
    'flash_bytes':flash_bytes,'flash_free_bytes':61440-flash_bytes,'static_sram_bytes':sram_bytes,'new_persistent_sram_bytes':5,
    'asset_encoding':{'rabbit_material_ids':'Lossless four-bit packing, 2304 -> 1152 bytes; doubled logical base avoids per-pixel relocation adds.',
                      'spring_rows':'Lossless frame-1/frame-4 sharing, 576 -> 480 bytes; all six original frames verified.'},
    'render_updates':32000,'render_misses':0,
    'render_checks':{name:{key:data[key] for key in ['attempts','minimum_margin_cycles','profiled_stack_bytes','profiled_stack_headroom','simulation_budget','butterfly_drawn_updates']} for name,data in checks.items()},
    'chat_flow_checks':{name:{key:checks[name][key] for key in ['chat_bytes_consumed','chat_chunk_acks','chat_pages_displayed','online_menu_neutral_input_checks','host_physics_steps_during_menu']} for name in ['client-chat','host-chat']},
    'client_delivery':{name:checks[name]['network_delivery_audit'] for name in ['client','client-footer','client-chat']},
    'browser_motion_respawn_and_menu_passed':True,'native_link_objects':45,'native_link_and_original_import_replay_passed':True,
    'private_kernel_audit_passed':True,'sd_audio_bundle_unchanged':True,'hardware_safe_spi_bulk_source_unchanged':True,
    'limitations':['Emulated rendering deadlines and pixel checks; no displayed-FPS or real-hardware certification.',
                   'Synthetic established host/client traffic; no real Internet startup, packet loss or late-join validation.',
                   'Host rendering fixture has four human slots; local fixture executes three bots; client consumes authoritative worlds.',
                   'Packing trades some rendering cycles for flash space; the reported margins include that cost.',
                   'Chat receives messages; no controller text-entry or send interface. Unsupported glyphs display a question mark.',
                   'Online menu does not pause the match; the player remains vulnerable.'],
    'source_sha256':{name:sha(root/name) for name in files},'cuex':cuex,
}
(root/'tests/features72_measurement.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({key:report[key] for key in ['build','rom_sha256','render_updates','render_misses','flash_bytes','flash_free_bytes','static_sram_bytes','published']},indent=2))
