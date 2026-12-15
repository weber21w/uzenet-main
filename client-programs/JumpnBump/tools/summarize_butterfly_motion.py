"""Verify build 73, source provenance, exact audio/font results and deadlines."""
from pathlib import Path
import hashlib,json,re,subprocess,tempfile
root=Path(__file__).resolve().parents[1];base=root/'tests/build'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def read(name):return json.loads((base/name).read_text())
def sources(data):
    for name,value in data.get('source_sha256',{}).items():assert sha(root/name)==value,name
rom=root/'default/JUMPNBMP.UZE';elf=root/'default/JumpnBump.elf';digest=sha(rom)
assert json.loads((root/'official-rom.json').read_text())['build']==73
assert all(sha(root/'default'/name)==digest for name in ['JumpnBump.uze','JumpnBump-uzenet.uze'])
assert rom.read_bytes()[121*512:]==(base/'butterfly73-reference72/JUMPNBMP.UZE').read_bytes()[121*512:]
previous=json.loads((root/'tests/features72_measurement.json').read_text())
assert previous['build']==72 and previous['rom_sha256']==sha(base/'butterfly73-reference72/JUMPNBMP.UZE')
for name in ['gameplay/jnb_bot_nav.S','gameplay/jnb_bot_nav_ref.inc','videoModeRcProAm/m18_blit.s','kernel/uzeboxVideoEngineCore.s']:
    assert sha(root/name)==previous['source_sha256'][name],name
table={s[3]:(int(s[0],16),int(s[1],16)) for line in subprocess.check_output(['avr-nm','-S',elf],text=True).splitlines() if len(s:=line.split())==4}
with tempfile.TemporaryDirectory(prefix='jnb-motion-proof-') as tmp:
    p=Path(tmp)/'flash.bin';subprocess.run(['avr-objcopy','-O','binary','-R','.eeprom',elf,p],check=True);flash=p.read_bytes()
assert rom.read_bytes()[512:512+len(flash)]==flash
at,count=table['net_font'];assert count==84
packed=flash[at:at+count]
source=(root/'data/net_font.inc').read_text().split('net_font[42][5]',1)[1].split('{',1)[1].split('};',1)[0]
rows=[int(n) for n in re.findall(r'\b[0-7]\b',re.sub(r'/\*.*?\*/','',source,flags=re.S))]
assert len(rows)==210 and [((packed[i//5*2]|packed[i//5*2+1]<<8)>>(i%5*3))&7 for i in range(210)]==rows
size=subprocess.check_output(['avr-size',elf],text=True).splitlines()[-1].split()
flash_bytes=int(size[0])+int(size[1]);sram=int(size[1])+int(size[2]);assert (flash_bytes,sram)==(61428,3876)
assert 'jnb_sfx_scale' not in table
motion=read('butterfly73-motion/results.json');compositor=read('butterfly59-unit/results.json')
ui=read('features72-ui-unit/results.json');mix=read('assembly58-mix-unit-irq/results.json')
assert motion['passed'] and motion['cases']==100000;sources(motion)
assert motion['clocks'][:4]==[16,350,0,239]
assert compositor['passed'] and compositor['cases']==42752 and compositor['production_sha256']==sha(root/'gameplay/jnb_butterfly.s')
assert all(compositor[n]>0 for n in ['drawn','capacity_skips','reused_cells','clipped','budget_skips'])
assert ui['passed'] and ui['cases']==280898;sources(ui)
assert mix['passed'] and mix['interrupts'] and mix['pcm_pairs']==65536 and mix['spi_reads']==587776
assert min(mix['minimum_read_delay'],mix['minimum_write_period'])>=17
assert mix['production_sha256']==sha(root/'audio/jnb_mix.s')
names=['host','host-footer','local-footer','client','client-footer','client-chat','host-chat']
checks={name:read('butterfly73-'+name+'/results.json') for name in names}
for name,data in checks.items():
    assert data['passed'] and data['complete'] and data['build']==73 and data['rom_sha256']==digest,name
    assert data['attempts']==(20000 if name=='host' else 2000) and data['pixel_oracle_attempts']==data['attempts']
    assert not any(data[k] for k in ['late','invalid_load_attempts','blocked_raster_entries','network_pump_blocked_rasters'])
    assert data['minimum_margin_cycles']>0 and data['profiled_stack_headroom']>0
    assert data['network_pump_calls']==data['network_pump_restore_checks']
for name in ['client','client-footer','client-chat']:
    data=checks[name];delivery=data['network_delivery_audit']
    assert data['butterfly_drawn_updates']>500 and data['butterfly_unique_positions']>100
    assert delivery['offered_records']==delivery['accepted_after_drain'] and not delivery['peer_queue_bytes_after_drain']
    assert data['simulation_budget']['input_calls']==data['simulation_budget']['physics_calls']==0
assert checks['local-footer']['simulation_budget']['maximum_bot_slots']==3
assert checks['host']['simulation_budget']['maximum_bot_slots']==0
for name in ['client-chat','host-chat']:
    data=checks[name];assert (data['chat_bytes_consumed'],data['chat_chunk_acks'],data['chat_pages_displayed'])==(128,10,5)
    assert data['online_menu_neutral_input_checks']>=180
assert checks['host-chat']['host_physics_steps_during_menu']>=180
for name in ['butterfly73-browser.json','features72-menu-browser.json','motion-browser.json','respawn-browser.json']:
    data=read(name);assert data['passed'] and data['rom_sha256']==digest,name
audit=read('assembly73-audit/results.json');private=read('kernel73-private-audit.json')
assert audit['passed'] and audit['candidate_rom_sha256']==digest and audit['linked_objects']==46
assert not audit['production_c_compile_commands'] and not audit['production_link_lto'] and audit['untuned_import_flash_byte_identical_to_build54']
assert private['passed'] and private['rom_sha256']==digest and not private['uses_shared_kernel_sources']
assert sha(root/'kernel/spiram.s')=='785d9a4654b424faae7ac7af702f577aac16938143d827b3126398dcbb01a42b'
cuex=checks['host']['cuex']
for data in [motion,compositor,ui,mix,*checks.values()]:
    assert data['cuex']['uses_current_checkout']
    assert all(cuex['source_sha256'][name]==value for name,value in data['cuex']['source_sha256'].items())
for name,value in cuex['source_sha256'].items():assert sha(Path(cuex['source_path'])/name)==value
build=(base/'assembly73-build.log').read_text()
for marker in ['PASS source-row alignment:','PASS memory:','Mode 18 linked CALL timing validation: PASS']:assert marker in build
commit=read('butterfly73-upstream/commit.json')['sha'];assert commit=='f5e7ae9a388fd085d9277230e2f12bf9c99c5619'
files=['gameplay/jnb_butterfly.s','gameplay/jnb_butterfly_motion.s','gameplay/jnb_butterfly_ref.c','audio/jnb_mix.s','gameplay/jnb_text.S',
       'gameplay/jnb_ui.S','assembly/game.s','assembly/BASELINE.json','default/Makefile','official-rom.json','tools/pack_status_font.py',
       'tools/render_deadline.c','tools/run_render_deadline.py','tools/check_butterfly.js','tools/summarize_butterfly_motion.py',
       'tests/avr_butterfly_motion_test.c','tests/run_avr_butterfly_motion.py','tests/avr_butterfly_test.c','tests/run_avr_butterflies.py','tests/run_avr_sfx_mix.py']
report={
    'build':73,'published':False,'rom_sha256':digest,
    'upstream':{'repository':'https://github.com/fabiangreffrath/jumpnbump','commit':commit,
                'source_url':f'https://github.com/fabiangreffrath/jumpnbump/blob/{commit}/main.c#L1634',
                'downloaded_main_sha256':sha(base/'butterfly73-upstream/main.c')},
    'change':'Replace triangular drift with independently seeded random acceleration, bounded velocity, map/boundary rebounds and direction-aware 0..5..1 wing animation at two updates per pose.',
    'adaptation':{'position_fraction_bits':8,'velocity_and_acceleration_scale':65536,'acceleration_limit':1024,
                  'horizontal_random_acceleration':[-64,63],'vertical_random_acceleration':[-32,31],
                  'velocity_limit':[-32768,32767],'spawn':[72,104],'initial_velocity':[16384,16384],
                  'spi_state_address':'bank 0 D0B0..D0C3','spi_state_bytes':20,'new_persistent_avr_sram_bytes':0},
    'unit_cases':{'motion_and_abi':100000,'composition_and_hud':42752,'ui_and_chat':280898,'sfx_calls':5120,'pcm_pairs':65536,'spi_sfx_samples':587776},
    'trajectory_trace':{'updates':50000,'x_bounds':[16,350],'y_bounds':[0,239]},
    'space_recovery':{'status_font_bytes_before':210,'status_font_bytes_after':84,'status_font_original_rows_verified':210,
                      'sfx':'FMULS implements exact signed truncation, removing the 256-byte scale table; audio output is unchanged.',
                      'butterfly':'Destination pointers are computed per row; omit the unused pink palette. Use nearby RCALLs and shared SPI arguments.',
                      'status_messages':'Shorten connecting, host-wait and joining labels; retain button hints.'},
    'render_updates':sum(d['attempts'] for d in checks.values()),'render_misses':0,
    'render_checks':{name:{k:d[k] for k in ['attempts','minimum_margin_cycles','profiled_stack_bytes','profiled_stack_headroom','butterfly_drawn_updates','butterfly_unique_positions']} for name,d in checks.items()},
    'flash_bytes':flash_bytes,'flash_free_bytes':61440-flash_bytes,'static_sram_bytes':sram,'native_link_objects':46,
    'browser_butterfly_controls_menu_and_respawn_passed':True,'chat_and_client_drain_checks_passed':True,
    'sd_audio_bundle_unchanged':True,'hardware_safe_spi_bulk_unchanged':True,
    'limitations':['Behavioral adaptation, not a bit-identical SDL port: 1/256-pixel positions, positive velocity cap one unit below original, fixed safe spawn and independent visual RNG.',
                   'One optional butterfly. Motion advances on changed game frames when the optional pass has spare RAM tiles; capacity exhaustion freezes the hidden decoration.',
                   'Current emulated renderer deadlines and pixels, not displayed FPS or real-hardware certification. Synthetic established network sessions, not real Internet startup.',
                   'An earlier ordinary-MUL mixer candidate missed 2/20000 host deadlines and was rejected; only the final FMULS candidate is reported here.'],
    'source_sha256':{name:sha(root/name) for name in files},'cuex':cuex,
}
assert report['render_updates']==32000
(root/'tests/butterfly_motion_measurement.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({key:report[key] for key in ['build','rom_sha256','render_updates','render_misses','flash_bytes','flash_free_bytes','static_sram_bytes','published']},indent=2))
