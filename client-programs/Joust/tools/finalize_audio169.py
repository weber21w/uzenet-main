"""Verify and archive build 169 assembly audio loader conversion evidence."""
import argparse,hashlib,json,re,shutil,subprocess,textwrap
from pathlib import Path
from types import SimpleNamespace
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--emulator',type=Path,required=True);p.add_argument('--shared-kernel',type=Path,required=True);a=p.parse_args()
n=ROOT/'default/native';base=n/'iteration298-build168';dest=n/'iteration299-build169'
read=lambda p:json.loads(p.read_text());sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
old=read(n/'iteration298-verification.json')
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
assert set(changed)=={'tools/native_audio_load_avr.S','tools/joust_audio_codegen.py','tools/native_synth_codegen.py','tools/build_native.py'},changed
assert (ROOT/'default/Makefile').read_text().replace('NETWORK_BUILD ?= 169','NETWORK_BUILD ?= 168')==(base/'source/default/Makefile').read_text()
assert sha(n/'kernel/joust_native_asset_banks.h')==sha(base/'kernel/joust_native_asset_banks.h')
rom=ROOT/'default/JOUST78.UZE';image=rom.read_bytes();rom_sha=sha(rom)
assert len(image)==187904 and image[61952:]==(base/'JOUST78.UZE').read_bytes()[61952:] and image[61952:]==(n/'JOUST-DATA.bin').read_bytes()
offset=program=0
for line in (n/'JOUST78.hex').read_text().splitlines():
 r=bytes.fromhex(line[1:]);count=r[0];address=int.from_bytes(r[1:3],'big')
 if r[3]==4:offset=int.from_bytes(r[4:6],'big')<<16
 if r[3]==0:assert image[512+offset+address:512+offset+address+count]==r[4:4+count];program+=count
assert program==60418 and all(v==255 for v in image[512+program:61952])
assert all(s in (n/'sram_budget.txt').read_text() for s in ('Fixed SRAM: 1935','RAM tiles: 62','Stack space: 177','Required stack reserve: 176'))
assert 'dependency=native/JOUST-DATA.bin' in (n/'gameinfo.properties').read_text() and '169' in (n/'kernel/joust_network_compat.h').read_text()
def nm(path):return {v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(path)],text=True).splitlines() if len(v:=l.split())==3}
sym=nm(n/'JOUST78.elf');assert sym['_end']==0x80104f
assert image[512+sym['JoustCellBits']:520+sym['JoustCellBits']]==bytes(1<<i for i in range(8))
assert sym['JoustNativePackedRamBytes']==972 and 'JoustReadPackedRam' not in sym
def assembly_kernel(link_map):
 for name in ('uzeboxCore','uzeboxVideoEngine','videoMode13','joust_chat','joust_frontend','joust_prediction'):
  assert not re.search(r'^LOAD .*?/'+name+r'\.o$',link_map,re.M),name
 for name in ('joustStartup','joustVideoMode','uzeboxVideoEngineCore','uzeboxSoundEngineCore'):
  assert re.search(r'^LOAD .*?/'+name+r'\.o$',link_map,re.M),name

link_map=(n/'JOUST78.map').read_text()
assembly_kernel(link_map)
assert not re.search(r'^LOAD .*?/joust_audio\.o$',link_map,re.M)
before=nm(base/'JOUST78.elf')
old_image=(base/'JOUST78.UZE').read_bytes()
def flash(cart,address,size):
 return cart[512+address:512+address+size]
audio_tables={'JoustAudioClips':95,'JoustAudioSoundMap':21,'JoustSynthOffsets':38,
              'JoustSynthLengths':19,'JoustSynthRecipes':704}
for name,size in audio_tables.items():
 assert flash(image,sym[name],size)==flash(old_image,before[name],size),name
for section in ('.text.JoustAudio_LoadPack','.text.JoustAudio_Init','.joust_audio_state',
                *('.progmem.data.'+name for name in audio_tables)):
 assert re.search(re.escape(section)+r'\s+0x[0-9a-f]+\s+0x[0-9a-f]+ [^\n]*native_audio_load_avr\.o',link_map),section
assert sym['joust_audio_voices']+16==sym['joust_audio_enabled']
assert sym['joust_audio_enabled']+1==sym['joust_chat']==before['joust_chat']
assert sym['ram']==before['ram']
sd=read(n/'sd169/result.json')
assert sd['stack_guard']==16 and sd['rom_sha256']==rom_sha and sd['sd_persistence'] and sd['reset_persistence']
def admission(path):
 t=path.read_text()
 v=re.search(r'admission detail: total_birds=(\d+) time_room=(\d+) time_plan=(\d+) max_work=(\d+)',t)
 return dict(zip(('bird_appearances','room_stops','budget_rejections','maximum_work'),map(int,v.groups())))
comparison={}
for name in ('spawn','respawn','tenbirds','battle'):
 comparison[name]=dict(baseline168=admission(base/'video'/(name+'_video_check.txt')),current169=admission(n/(name+'_video_check.txt')))
 q=comparison[name]
 assert q['current169']==q['baseline168']
cases='chat maxpool normal crowded dense offsets large battle landing hazards tenbirds groundbirds spawn respawn menu priority score title attract'.split();metrics=[]
synth=Path(Path('/tmp/joust169-synth-dir').read_text().strip())
synth_cases=['maxpool','respawn','battle','tenbirds','spawn']
for folder,backend,names in ((n,'spi',cases),(synth,'synth',synth_cases)):
 log=Path('/tmp/joust169-'+('video' if backend=='spi' else 'synth')+'.log').read_text()
 assert '62 additional sprite cells; all slots 0..61 referenced' in log and 'spawn feet layering:' in log
 for name in names:
  t=(folder/(name+'_video_check.txt')).read_text()
  assert all(x in t for x in ('bad_sync_frames=0 compositor_overruns=0','pace_misses=0','logic-field image-hold failures=0'))
  assert name+' source-sprite reference: 0 mismatches' in log
  lead=re.search(r'composition lead checks=(\d+) min_cycles_before_visible=(\d+)',t)
  assert int(lead[1])>0 and int(lead[2])>=5*1820
  metrics.append(dict(scene=name,backend=backend,fields=int(re.search(r'frames=(\d+) bad_sync',t)[1]),prepare=int(re.search(r'prepare cycles max=(\d+)',t)[1]),compositor=int(re.search(r'elapsed_cycles=\d+\.\.(\d+)',t)[1]),stack=int(re.search(r'stack high-water=(\d+)',t)[1]),guard=int(re.search(r'untouched_guard=(\d+)',t)[1]),lead_cycles=int(lead[2])))
assert sum(q['fields'] for q in metrics)==12220 and min(q['guard'] for q in metrics)>=16
paired=read(n/'room169/result.json');parity=read(n/'load169-parity/result.json');attract=read(n/'attract169/result.json');audio=read(n/'audio169/result.json');no_spi=read(n/'audio169-no-spi/result.json')
assert paired['rom_sha256']==parity['rom_sha256']==attract['rom_sha256']==rom_sha
assert paired['matched_states']>=120 and paired['steps'][0]==paired['steps'][1] and paired['uart_errors']==0 and paired['host_progress_preserved'] and paired['prediction_shared_state_unchanged'] and paired['back_quit_menu']
assert all(all(x) for x in paired['both_seat_reentry']) and all(paired['quit']) and all(paired['prediction_moving_steps'])
assert parity['updates']==384 and parity['mismatches']==0 and parity['baseline_ram_bytes']==parity['current_ram_bytes']==972 and parity['full_surviving_physical_game_ram_compared']
assert attract['two_ai_players'] and attract['wave']==20 and attract['normal_game_starts_wave1'] and attract['sd_untouched'] and attract['eeprom_untouched']
assert audio['True']['backend']==1 and audio['False']['backend']==2 and audio['synth_effects_checked']==19
assert no_spi['True']['backend']==no_spi['False']['backend']==2 and no_spi['synth_effects_checked']==19
assert all(no_spi[k]['audio_enabled'] and no_spi[k]['fallback_game_started'] for k in ('True','False'))
corrupt=read(n/'audio169-corrupt-final/result.json')
assert corrupt['True']['status']==7 and corrupt['True']['backend']==2 and corrupt['True']['corrupted_tail']
limit_dir=Path(Path('/tmp/joust169-pack-limit-dir').read_text().strip())
assert (limit_dir/'JOUST.SFX').stat().st_size==131072
capacity=read(n/'audio169-full-capacity/result.json')
assert capacity['True']['backend']==1 and capacity['False']['backend']==2
assert capacity['True']['stack_guard']==capacity['False']['stack_guard']==16
limit_rom=limit_dir/'native/JOUST78.UZE'
assert limit_rom.read_bytes()[61952:61952+131072]==(limit_dir/'JOUST.SFX').read_bytes()
assert sha(limit_rom)==sha(n/'audio169-full-capacity/with-bl5/JOUST78.UZE')
capacity['pack_bytes']=131072
capacity['rom_sha256']=sha(limit_rom)
probes=[attract,corrupt['True'],*paired['stack_probes'],*parity['stack_probes'],audio['True'],audio['False'],no_spi['True'],no_spi['False']]
for q in probes:assert q['stack_guard']==16 and q['stack_available']==177 and q['untouched_stack']>=16 and q['peak_stack']+q['untouched_stack']==177
for profile in ('offline','offline-nosample'):
 assert '62 RAM tiles' in Path(f'/tmp/joust169-{profile}.log').read_text()
 offline_map=Path(f'/tmp/joust169-{profile}/JOUST78.map').read_text()
 assembly_kernel(offline_map)
 assert not re.search(r'^LOAD .*?/joust_audio\.o$',offline_map,re.M)
 offline_symbols=nm(Path(f'/tmp/joust169-{profile}/JOUST78.elf'))
 assert 'JoustFrontendGlyph' in offline_symbols
 assert re.search(r'\.text\.JoustFrontendGlyph\s+0x[0-9a-f]+\s+0x[0-9a-f]+ [^\n]*native_chat_avr\.o',offline_map)
 assert not {'uart_rx_head','uart_rx_tail','uart_rx_buf','uart_tx_head','uart_tx_tail','uart_tx_buf'} & offline_symbols.keys()
emulator=a.emulator.resolve();git=lambda *args:subprocess.check_output(['git','-C',str(emulator),*args],text=True).strip()
assert not git('status','--porcelain') and git('ls-remote','origin','HEAD').split()[0]==git('rev-parse','HEAD')==old['emulator']['commit']
assert sha(emulator/'cuzebox')==old['emulator']['binary_sha256']
assert not dest.exists();dest.mkdir()
def copy(path,rel):
 target=dest/rel;target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(path,target)
for path in (rom,n/'JOUST78.elf',n/'JOUST78.hex',n/'JOUST78.map',n/'size.txt',n/'sram_budget.txt',n/'video_config.h',n/'network-source-sha256.txt',n/'spawn_preview.png',n/'maxpool_preview.png',n/'packrom.log',n/'gameinfo.properties',n/'JOUST-DATA.bin',n/'native_audio_load_avr.o'):copy(path,path.name)
for name in ('video','audio','no-spi','attract','synth','offline','offline-nosample','build','sd','room','parity','corrupt','corrupt-final','full-capacity'):
 copy(Path('/tmp/joust169-'+name+'.log'),name+'.log')
copy(base/'cuex-build.log','cuex-build.log')
copy(n/'iteration298-verification.json','baseline168-verification.json')
copy(n/'sd169/result.json','sd169-result.json')
for folder in ('room169','load169-parity','attract169','audio169','audio169-no-spi','audio169-corrupt-final','audio169-full-capacity'):
 copy(n/folder/'result.json',folder+'-result.json')
 for scopes in (n/folder).glob('*/synth-scopes.json'):copy(scopes,folder+'-'+scopes.parent.name+'-synth-scopes.json')
copy(n/'load169-parity/states.bin','parity-input-states.bin')
for path in (n/'kernel').rglob('*'):
 if path.is_file():copy(path,Path('kernel')/path.relative_to(n/'kernel'))
for name in cases:copy(n/(name+'_video_check.txt'),Path('video')/(name+'_video_check.txt'))
for name in synth_cases:copy(synth/(name+'_video_check.txt'),'synth-'+name+'-video.txt')
extra={ROOT/name for name in ('AGENTS.md','HANDOFF.md','README.md','default/Makefile','kernel/videoMode13/videoMode13.c','kernel/uzeboxVideoEngine.c','tools/check_native_video.py','tools/check_chat_assembly.py','tests/native_video_headless.c','tests/native_blit_test.c','docs/iteration_299_audio_loader.md','docs/reference/audio_loader_build168.c.txt')}
extra.add(ROOT/'tools/finalize_audio169.py')
# Preserve the executed harnesses and their local imports with this build.
extra.update(ROOT/'tools'/name for name in ('check_joust_room.py','check_joust_attract.py','check_audio_runtime.py','check_packed_state_parity.py','check_joust_sd_scores.py','measure_attract_combat.py','controller8.py','emulator_api.py','stack_probe.py','joust_ram_layout.py','rip_7800_gfx.py'))
extra.add(ROOT/'tests/port_parity.c')
copy(Path('/tmp/joust169-parity.py'),'replay_build169.py')
for path in sorted(set(inputs)|extra):copy(path,Path('source')/path.relative_to(ROOT))
copy(ROOT/'default/audio-complete/JOUST.SFX','audio/JOUST.SFX')
copy(limit_rom,'audio/full-capacity-test.UZE')
limit=read(n/'score_value123-service-limitation.json');copy(n/'score_value123-service-limitation.json','score-service-limitation.json')
assert not any(p.suffix.lower() in ('.key','.crt','.pem','.p12','.pfx','.zip') for p in dest.rglob('*') if p.is_file())
report=dict(build=169,published=False,rom_sha256=rom_sha,program_bytes=program,flash_free=61440-program,ram_tiles=62,fixed_sram=1935,stack_available=177,required_stack_reserve=176,required_test_guard=16,game_state_bytes=972,peak_stack=max([m['stack'] for m in metrics]+[q['peak_stack'] for q in probes]),minimum_untouched_stack=min([m['guard'] for m in metrics]+[q['untouched_stack'] for q in probes]),emulator=old['emulator'],baseline168_archive_verified=True,source_provenance_verified=True,changed_production_inputs=changed,shared_kernel_hashes_unchanged=old['shared_kernel_hashes_unchanged'],admission_comparison=comparison,estimated_budget_lines=65,traversal_continues_after_estimate_rejection=True,private_kernel_assembly_only=True,native_audio_tables=audio_tables,corrupt_audio=corrupt,max_capacity_audio=capacity,compiled_c_removed=["joust_audio.c"],local_score_io=sd,paired=paired,native_parity=parity,attract=attract,audio=audio,no_spi_audio=no_spi,metrics=metrics,video_fields=sum(m['fields'] for m in metrics),minimum_visible_lead_cycles=min(m['lead_cycles'] for m in metrics),worst_prepare=max(m['prepare'] for m in metrics),worst_compositor=max(m['compositor'] for m in metrics),packrom_dependency=True,single_uze=True,hardware_tested=False)
report['evidence_sha256']={str(p.relative_to(dest)):sha(p) for p in sorted(dest.rglob('*')) if p.is_file()}
(n/'iteration299-verification.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','video_fields','minimum_visible_lead_cycles','peak_stack','admission_comparison')},indent=2))
