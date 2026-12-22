"""Verify and archive build 171 assembly-only native ROM conversion evidence."""
import argparse,hashlib,json,re,shutil,subprocess,textwrap
from pathlib import Path
from types import SimpleNamespace
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--emulator',type=Path,required=True);p.add_argument('--shared-kernel',type=Path,required=True);a=p.parse_args()
n=ROOT/'default/native';base=n/'iteration300-build170';dest=n/'iteration301-build171'
read=lambda p:json.loads(p.read_text());sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
old=read(n/'iteration300-verification.json')
assert {str(p.relative_to(base)) for p in base.rglob('*') if p.is_file()}==set(old['evidence_sha256'])
for rel,want in old['evidence_sha256'].items():assert sha(base/rel)==want,rel
for rel,want in old['shared_kernel_hashes_unchanged'].items():assert sha(a.shared_kernel/rel)==want,rel
def provenance(source,baseline):
 block=source[source.index('        inputs=[ROOT/'):source.index('        for source in inputs:')]
 ctx=dict(ROOT=ROOT,args=SimpleNamespace(kernel=ROOT/'kernel',uzenet_firmware=ROOT/'firmware-client'));exec(textwrap.dedent(block),ctx)
 inputs=ctx['inputs']
 if baseline:inputs=[p for p in inputs if (base/'source'/p.relative_to(ROOT)).exists()]
 h=hashlib.sha256(b'Joust v1 development source provenance\0')
 for path in inputs:h.update((base/'source'/path.relative_to(ROOT) if baseline else path).read_bytes().replace(b'\r\n',b'\n'))
 h.update((ROOT/'default/audio-complete/JOUST.SFX').read_bytes());h.update(str((184,38)).encode());return h.hexdigest(),inputs
assert provenance((base/'source/tools/build_native.py').read_text(),True)[0]==(base/'network-source-sha256.txt').read_text().strip()
digest,inputs=provenance((ROOT/'tools/build_native.py').read_text(),False);assert digest==(n/'network-source-sha256.txt').read_text().strip()
changed=[str(p.relative_to(ROOT)) for p in inputs if not (base/'source'/p.relative_to(ROOT)).exists() or p.read_bytes()!=(base/'source'/p.relative_to(ROOT)).read_bytes()]
assert set(changed)==set('joust_net.c kernel/joustStartup.S tools/build_native.py tools/native_net_queries_avr.h tools/native_net_lifecycle_avr.S tools/native_net_pump_avr.S tools/native_net_score_row_avr.S tools/native_nmi_sfx_avr.S tools/native_schedule_sfx_avr.S'.split()),changed
assert (ROOT/'default/Makefile').read_text().replace('NETWORK_BUILD ?= 171','NETWORK_BUILD ?= 170')==(base/'source/default/Makefile').read_text()
assert sha(n/'kernel/joust_native_asset_banks.h')==sha(base/'kernel/joust_native_asset_banks.h')
rom=ROOT/'default/JOUST78.UZE';image=rom.read_bytes();rom_sha=sha(rom)
assert len(image)==187904 and image[61952:]==(base/'JOUST78.UZE').read_bytes()[61952:] and image[61952:]==(n/'JOUST-DATA.bin').read_bytes()
offset=program=0
for line in (n/'JOUST78.hex').read_text().splitlines():
 r=bytes.fromhex(line[1:]);count=r[0];address=int.from_bytes(r[1:3],'big')
 if r[3]==4:offset=int.from_bytes(r[4:6],'big')<<16
 if r[3]==0:assert image[512+offset+address:512+offset+address+count]==r[4:4+count];program+=count
assert program==60044 and all(v==255 for v in image[512+program:61952])
assert all(s in (n/'sram_budget.txt').read_text() for s in ('Fixed SRAM: 1935','RAM tiles: 62','Stack space: 177','Required stack reserve: 176'))
assert 'dependency=native/JOUST-DATA.bin' in (n/'gameinfo.properties').read_text() and '171' in (n/'kernel/joust_network_compat.h').read_text()
def nm(path):return {v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(path)],text=True).splitlines() if len(v:=l.split())==3}
sym=nm(n/'JOUST78.elf');assert sym['_end']==0x80104f
assert image[512+sym['JoustCellBits']:520+sym['JoustCellBits']]==bytes(1<<i for i in range(8))
assert sym['JoustNativePackedRamBytes']==972 and 'JoustReadPackedRam' not in sym
def verify_assembly_link(link_map,sample=True):
 forbidden=('joust_net','joust_native','joust_audio','joust_frontend','joust_prediction','joust_chat',
            'platform_stub','uzeboxCore','uzeboxVideoEngine','videoMode13')
 for name in forbidden:
  assert not re.search(r'^LOAD .*?/'+name+r'\.o$',link_map,re.M),name
 assert 'ltrans' not in link_map
 lib_objects=set(re.findall(r'^/[^\n]+?\.a\(([^)]+)\)',link_map,re.M))
 assert lib_objects==({'_exit.o','memset.o'} if sample else {'_exit.o'}),lib_objects
 for name in ('joustStartup','joustVideoMode','uzeboxVideoEngineCore','uzeboxSoundEngineCore'):
  assert re.search(r'^LOAD .*?/'+name+r'\.o$',link_map,re.M),name

link_map=(n/'JOUST78.map').read_text()
verify_assembly_link(link_map)
assert image==Path('/tmp/joust171-before-assembly-driver.UZE').read_bytes()
clean_dir=Path(Path('/tmp/joust171-clean-audit-dir').read_text().strip())
clean_sources=(clean_dir/'translation-units.txt').read_text().splitlines()
assert len(clean_sources)==139 and len(set(clean_sources))==139
assert all(Path(source).suffix in ('.S','.s') for source in clean_sources)
assert sha(clean_dir/'native/JOUST78.hex')==sha(n/'JOUST78.hex')
before=nm(base/'JOUST78.elf')
assert sym['ram']==before['ram'] and sym['joust_chat']==before['joust_chat']
for name,owner in (('JoustNet_Pump','native_net_pump_avr'),('JoustNet_ScoreRowReply','native_net_score_row_avr'),
                   ('JoustNet_Init','native_net_lifecycle_avr'),('JoustNet_Stop','native_net_lifecycle_avr'),
                   ('abort','joustStartup')):
 assert re.search(r'\.text\.'+name+r'\s+0x[0-9a-f]+\s+0x[0-9a-f]+ [^\n]*'+owner+r'\.o',link_map),name
score_row=read(n/'score-row171-final/result.json')
assert score_row['cases']==768 and score_row['mismatches']==0 and score_row['pump_cases']==7
assert 'layout assertions passed' in Path('/tmp/joust171-network-abi.log').read_text()
sd=read(n/'sd171/result.json')
assert sd['stack_guard']==16 and sd['rom_sha256']==rom_sha and sd['sd_persistence'] and sd['reset_persistence']
def admission(path):
 t=path.read_text()
 v=re.search(r'admission detail: total_birds=(\d+) time_room=(\d+) time_plan=(\d+) max_work=(\d+)',t)
 return dict(zip(('bird_appearances','room_stops','budget_rejections','maximum_work'),map(int,v.groups())))
comparison={}
for name in ('spawn','respawn','tenbirds','battle'):
 comparison[name]=dict(baseline170=admission(base/'video'/(name+'_video_check.txt')),current171=admission(n/(name+'_video_check.txt')))
 q=comparison[name]
 assert q['current171']==q['baseline170']
cases='chat maxpool normal crowded dense offsets large battle landing hazards tenbirds groundbirds spawn respawn menu priority score title attract'.split();metrics=[]
synth=Path(Path('/tmp/joust171-synth-dir').read_text().strip())
synth_cases=['maxpool','respawn','battle','tenbirds','spawn']
for folder,backend,names in ((n,'spi',cases),(synth,'synth',synth_cases)):
 log=Path('/tmp/joust171-'+('video' if backend=='spi' else 'synth')+'.log').read_text()
 assert '62 additional sprite cells; all slots 0..61 referenced' in log and 'spawn feet layering:' in log
 for name in names:
  t=(folder/(name+'_video_check.txt')).read_text()
  assert all(x in t for x in ('bad_sync_frames=0 compositor_overruns=0','pace_misses=0','logic-field image-hold failures=0'))
  assert name+' source-sprite reference: 0 mismatches' in log
  lead=re.search(r'composition lead checks=(\d+) min_cycles_before_visible=(\d+)',t)
  assert int(lead[1])>0 and int(lead[2])>=5*1820
  metrics.append(dict(scene=name,backend=backend,fields=int(re.search(r'frames=(\d+) bad_sync',t)[1]),prepare=int(re.search(r'prepare cycles max=(\d+)',t)[1]),compositor=int(re.search(r'elapsed_cycles=\d+\.\.(\d+)',t)[1]),stack=int(re.search(r'stack high-water=(\d+)',t)[1]),guard=int(re.search(r'untouched_guard=(\d+)',t)[1]),lead_cycles=int(lead[2])))
assert sum(q['fields'] for q in metrics)==12220 and min(q['guard'] for q in metrics)>=16
paired=read(n/'room171/result.json');parity=read(n/'net171-parity/result.json');attract=read(n/'attract171/result.json');audio=read(n/'audio171/result.json');no_spi=read(n/'audio171-no-spi/result.json')
assert paired['rom_sha256']==parity['rom_sha256']==attract['rom_sha256']==rom_sha
assert paired['matched_states']>=120 and paired['steps'][0]==paired['steps'][1] and paired['uart_errors']==0 and paired['host_progress_preserved'] and paired['prediction_shared_state_unchanged'] and paired['back_quit_menu']
assert all(all(x) for x in paired['both_seat_reentry']) and all(paired['quit']) and all(paired['prediction_moving_steps'])
assert parity['updates']==384 and parity['mismatches']==0 and parity['baseline_ram_bytes']==parity['current_ram_bytes']==972 and parity['full_surviving_physical_game_ram_compared']
assert attract['two_ai_players'] and attract['wave']==20 and attract['normal_game_starts_wave1'] and attract['sd_untouched'] and attract['eeprom_untouched']
assert audio['True']['backend']==1 and audio['False']['backend']==2 and audio['synth_effects_checked']==19
assert no_spi['True']['backend']==no_spi['False']['backend']==2 and no_spi['synth_effects_checked']==19
assert all(no_spi[k]['audio_enabled'] and no_spi[k]['fallback_game_started'] for k in ('True','False'))
probes=[attract,score_row['stack_probe'],*paired['stack_probes'],*parity['stack_probes'],audio['True'],audio['False'],no_spi['True'],no_spi['False']]
for q in probes:assert q['stack_guard']==16 and q['stack_available']==177 and q['untouched_stack']>=16 and q['peak_stack']+q['untouched_stack']==177
profiles={}
for profile in ('offline','offline-nosample','online-nosample'):
 assert '62 RAM tiles' in Path(f'/tmp/joust171-{profile}-final.log').read_text()
 folder=Path(f'/tmp/joust171-{profile}-final')
 verify_assembly_link((folder/'JOUST78.map').read_text(),sample=profile=='offline')
 assert (folder/'JOUST78.hex').read_bytes()==Path(f'/tmp/joust171-{profile}/JOUST78.hex').read_bytes()
 profiles[profile]=dict(hex_sha256=sha(folder/'JOUST78.hex'),assembly_only=True)

offline_audio=read(n/'audio171-offline/result.json')
for resident,backend in (('True',1),('False',2)):
 assert offline_audio[resident]['backend']==backend and offline_audio[resident]['stack_guard']==16
offline_attract=read(n/'attract171-offline-nosample/result.json')
assert offline_attract['normal_game_starts_wave1'] and offline_attract['stack_guard']==16
silent_room=read(n/'room171-nosample-final/result.json')
assert silent_room['matched_states']>=120 and all(silent_room['quit']) and silent_room['uart_errors']==0
for profile,result in (('offline-nosample',offline_attract),('online-nosample',silent_room)):
 assert sha(Path(f'/tmp/joust171-{profile}/JOUST78.UZE'))==result['rom_sha256']
assert sha(Path('/tmp/joust171-offline/JOUST78.UZE'))==sha(n/'audio171-offline/with-bl5/JOUST78.UZE')
emulator=a.emulator.resolve();git=lambda *args:subprocess.check_output(['git','-C',str(emulator),*args],text=True).strip()
assert not git('status','--porcelain') and git('ls-remote','origin','HEAD').split()[0]==git('rev-parse','HEAD')==old['emulator']['commit']
assert sha(emulator/'cuzebox')==old['emulator']['binary_sha256']
assert not dest.exists();dest.mkdir()
def copy(path,rel):
 target=dest/rel;target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(path,target)
for path in (rom,n/'JOUST78.elf',n/'JOUST78.hex',n/'JOUST78.map',n/'size.txt',n/'sram_budget.txt',n/'video_config.h',n/'network-source-sha256.txt',n/'spawn_preview.png',n/'maxpool_preview.png',n/'packrom.log',n/'gameinfo.properties',n/'JOUST-DATA.bin',n/'native_net_lifecycle_avr.o',n/'native_net_pump_avr.o',n/'native_net_score_row_avr.o'):copy(path,path.name)
for name in ('video','audio','no-spi','attract','synth','offline-final','offline-nosample-final','online-nosample-final','audio-offline','attract-offline-nosample','room-nosample','room-nosample-final','score-row-final','network-abi','build','sd','room','parity'):
 copy(Path('/tmp/joust171-'+name+'.log'),name+'.log')
copy(clean_dir/'translation-units.txt','clean-build-translation-units.txt')
copy(clean_dir/'avr-driver.log','clean-build-avr-driver.log')
copy(Path('/tmp/joust171-clean-audit.log'),'clean-build.log')
copy(base/'cuex-build.log','cuex-build.log')
copy(n/'iteration300-verification.json','baseline170-verification.json')
copy(n/'sd171/result.json','sd171-result.json')
for folder in ('room171','net171-parity','attract171','audio171','audio171-no-spi'):
 copy(n/folder/'result.json',folder+'-result.json')
 for scopes in (n/folder).glob('*/synth-scopes.json'):copy(scopes,folder+'-'+scopes.parent.name+'-synth-scopes.json')
for folder in ('audio171-offline','attract171-offline-nosample','room171-nosample-final','score-row171-final'):
 copy(n/folder/'result.json',folder+'-result.json')
for profile in profiles:
 copy(Path(f'/tmp/joust171-{profile}-final/JOUST78.map'),profile+'/JOUST78.map')
 copy(Path(f'/tmp/joust171-{profile}/JOUST78.UZE'),profile+'/JOUST78.UZE')
copy(n/'net171-parity/states.bin','parity-input-states.bin')
for path in (n/'kernel').rglob('*'):
 if path.is_file():copy(path,Path('kernel')/path.relative_to(n/'kernel'))
for name in cases:copy(n/(name+'_video_check.txt'),Path('video')/(name+'_video_check.txt'))
for name in synth_cases:copy(synth/(name+'_video_check.txt'),'synth-'+name+'-video.txt')
extra={ROOT/name for name in ('AGENTS.md','HANDOFF.md','README.md','default/Makefile','kernel/videoMode13/videoMode13.c','kernel/uzeboxVideoEngine.c','tools/check_native_video.py','tools/check_chat_assembly.py','tests/native_video_headless.c','tests/native_blit_test.c','docs/iteration_301_assembly_rom.md','docs/reference/network_build170.c.txt','tools/check_score_row_avr.py','tools/check_sfx_schedule_avr.py','tests/native_score_row_avr.c','tests/native_net_pump_avr.c')}
extra.add(ROOT/'tools/finalize_assembly171.py')
# Preserve the executed harnesses and their local imports with this build.
extra.update(ROOT/'tools'/name for name in ('check_joust_room.py','check_joust_attract.py','check_audio_runtime.py','check_packed_state_parity.py','check_joust_sd_scores.py','measure_attract_combat.py','controller8.py','emulator_api.py','stack_probe.py','joust_ram_layout.py','rip_7800_gfx.py'))
extra.add(ROOT/'tests/port_parity.c')
copy(Path('/tmp/joust171-parity.py'),'replay_build171.py')
for path in sorted(set(inputs)|extra):copy(path,Path('source')/path.relative_to(ROOT))
copy(ROOT/'default/audio-complete/JOUST.SFX','audio/JOUST.SFX')
limit=read(n/'score_value123-service-limitation.json');copy(n/'score_value123-service-limitation.json','score-service-limitation.json')
assert not any(p.suffix.lower() in ('.key','.crt','.pem','.p12','.pfx','.zip') for p in dest.rglob('*') if p.is_file())
report=dict(build=171,published=False,rom_sha256=rom_sha,program_bytes=program,flash_free=61440-program,ram_tiles=62,fixed_sram=1935,stack_available=177,required_stack_reserve=176,required_test_guard=16,game_state_bytes=972,peak_stack=max([m['stack'] for m in metrics]+[q['peak_stack'] for q in probes]),minimum_untouched_stack=min([m['guard'] for m in metrics]+[q['untouched_stack'] for q in probes]),emulator=old['emulator'],baseline170_archive_verified=True,source_provenance_verified=True,changed_production_inputs=changed,shared_kernel_hashes_unchanged=old['shared_kernel_hashes_unchanged'],admission_comparison=comparison,estimated_budget_lines=65,traversal_continues_after_estimate_rejection=True,private_kernel_assembly_only=True,default_assembly_only=True,clean_assembly_translation_units=len(clean_sources),profiles=profiles,score_row=score_row,offline_sample_audio=offline_audio,offline_nosample_attract=offline_attract,online_nosample_room=silent_room,compiled_c_removed=["joust_net.c","src/platform_stub.c"],local_score_io=sd,paired=paired,native_parity=parity,attract=attract,audio=audio,no_spi_audio=no_spi,metrics=metrics,video_fields=sum(m['fields'] for m in metrics),minimum_visible_lead_cycles=min(m['lead_cycles'] for m in metrics),worst_prepare=max(m['prepare'] for m in metrics),worst_compositor=max(m['compositor'] for m in metrics),packrom_dependency=True,single_uze=True,hardware_tested=False)
report['evidence_sha256']={str(p.relative_to(dest)):sha(p) for p in sorted(dest.rglob('*')) if p.is_file()}
(n/'iteration301-verification.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','video_fields','minimum_visible_lead_cycles','peak_stack','admission_comparison')},indent=2))
