"""Verify and archive build 155 sprite admission evidence."""
import argparse,hashlib,json,re,shutil,subprocess,textwrap
from pathlib import Path
from types import SimpleNamespace
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--emulator',type=Path,required=True);p.add_argument('--shared-kernel',type=Path,required=True);a=p.parse_args()
n=ROOT/'default/native';base=n/'iteration284-build154';dest=n/'iteration285-build155'
read=lambda p:json.loads(p.read_text());sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
old=read(n/'iteration284-verification.json')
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
assert set(changed)==set('tools/native_plan_sprite_avr.S tools/native_object_plan.h tools/build_native.py'.split()),changed
assert (ROOT/'default/Makefile').read_text().replace('NETWORK_BUILD ?= 155','NETWORK_BUILD ?= 154')==(base/'source/default/Makefile').read_text()
assert (ROOT/'tools/build_native.py').read_text().replace("type=int,default=155,help='UzeNet","type=int,default=154,help='UzeNet")==(base/'source/tools/build_native.py').read_text()
assert sha(n/'kernel/joust_native_asset_banks.h')==sha(base/'kernel/joust_native_asset_banks.h')
rom=ROOT/'default/JOUST78.UZE';image=rom.read_bytes();rom_sha=sha(rom)
assert len(image)==187904 and image[61952:]==(base/'JOUST78.UZE').read_bytes()[61952:] and image[61952:]==(n/'JOUST-DATA.bin').read_bytes()
offset=program=0
for line in (n/'JOUST78.hex').read_text().splitlines():
 r=bytes.fromhex(line[1:]);count=r[0];address=int.from_bytes(r[1:3],'big')
 if r[3]==4:offset=int.from_bytes(r[4:6],'big')<<16
 if r[3]==0:assert image[512+offset+address:512+offset+address+count]==r[4:4+count];program+=count
assert program==61312 and all(v==255 for v in image[512+program:61952])
assert all(s in (n/'sram_budget.txt').read_text() for s in ('Fixed SRAM: 1935','RAM tiles: 62','Stack space: 177','Required stack reserve: 176'))
assert 'dependency=native/JOUST-DATA.bin' in (n/'gameinfo.properties').read_text() and '155' in (n/'kernel/joust_network_compat.h').read_text()
def nm(path):return {v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(path)],text=True).splitlines() if len(v:=l.split())==3}
sym=nm(n/'JOUST78.elf');assert sym['_end']==0x80104f
plan=read(n/'plan155/object-plan155-transactions.json')
assert plan['cases']==32768 and plan['time_rejection_preserves_traversal']
def admission(path):
 t=path.read_text()
 v=re.search(r'admission detail: total_birds=(\d+) time_room=(\d+) time_plan=(\d+) max_work=(\d+)',t)
 return dict(zip(('bird_appearances','room_stops','budget_rejections','maximum_work'),map(int,v.groups())))
comparison={}
for name in ('spawn','respawn','tenbirds','battle'):
 comparison[name]=dict(baseline154=admission(base/'video'/(name+'_video_check.txt')),current155=admission(n/(name+'_video_check.txt')))
 q=comparison[name]
 assert q['current155']['bird_appearances']>q['baseline154']['bird_appearances'] and q['current155']['room_stops']==0
cases='chat maxpool normal crowded dense offsets large battle landing hazards tenbirds groundbirds spawn respawn menu priority score title attract'.split();metrics=[]
synth=Path(Path('/tmp/joust155-synth-dir').read_text().strip())
synth_cases=['maxpool','respawn','battle','tenbirds','spawn']
for folder,backend,names in ((n,'spi',cases),(synth,'synth',synth_cases)):
 log=Path('/tmp/joust155-'+('video' if backend=='spi' else 'synth')+'.log').read_text()
 assert '62 additional sprite cells; all slots 0..61 referenced' in log and 'spawn feet layering:' in log
 for name in names:
  t=(folder/(name+'_video_check.txt')).read_text()
  assert all(x in t for x in ('bad_sync_frames=0 compositor_overruns=0','pace_misses=0','logic-field image-hold failures=0'))
  assert name+' source-sprite reference: 0 mismatches' in log
  lead=re.search(r'composition lead checks=(\d+) min_cycles_before_visible=(\d+)',t)
  assert int(lead[1])>0 and int(lead[2])>=1820
  metrics.append(dict(scene=name,backend=backend,fields=int(re.search(r'frames=(\d+) bad_sync',t)[1]),prepare=int(re.search(r'prepare cycles max=(\d+)',t)[1]),compositor=int(re.search(r'elapsed_cycles=\d+\.\.(\d+)',t)[1]),stack=int(re.search(r'stack high-water=(\d+)',t)[1]),guard=int(re.search(r'untouched_guard=(\d+)',t)[1]),lead_cycles=int(lead[2])))
assert sum(q['fields'] for q in metrics)==12220 and min(q['guard'] for q in metrics)>=16
paired=read(n/'room155/result.json');parity=read(n/'plan155-parity/result.json');attract=read(n/'attract155/result.json');audio=read(n/'audio155/result.json');no_spi=read(n/'audio155-no-spi/result.json')
assert paired['rom_sha256']==parity['rom_sha256']==attract['rom_sha256']==rom_sha
assert paired['matched_states']==138 and paired['steps']==[178,178] and paired['uart_errors']==0 and paired['host_progress_preserved'] and paired['prediction_shared_state_unchanged'] and paired['back_quit_menu']
assert all(all(x) for x in paired['both_seat_reentry']) and all(paired['quit']) and all(paired['prediction_moving_steps'])
assert parity['updates']==384 and parity['mismatches']==0 and parity['baseline_ram_bytes']==parity['current_ram_bytes']==972 and parity['full_surviving_physical_game_ram_compared']
assert attract['two_ai_players'] and attract['wave']==20 and attract['normal_game_starts_wave1'] and attract['sd_untouched'] and attract['eeprom_untouched']
assert audio['True']['backend']==1 and audio['False']['backend']==2 and audio['synth_effects_checked']==19
assert no_spi['True']['backend']==no_spi['False']['backend']==2 and no_spi['synth_effects_checked']==19
assert all(no_spi[k]['audio_enabled'] and no_spi[k]['fallback_game_started'] for k in ('True','False'))
probes=[attract,*paired['stack_probes'],*parity['stack_probes'],audio['True'],audio['False'],no_spi['True'],no_spi['False']]
for q in probes:assert q['stack_guard']==16 and q['stack_available']==177 and q['untouched_stack']>=16 and q['peak_stack']+q['untouched_stack']==177
assert Path('/tmp/joust155-offline/JOUST78.elf').exists() and '62 RAM tiles' in Path('/tmp/joust155-offline.log').read_text()
emulator=a.emulator.resolve();git=lambda *args:subprocess.check_output(['git','-C',str(emulator),*args],text=True).strip()
assert not git('status','--porcelain') and git('ls-remote','origin','HEAD').split()[0]==git('rev-parse','HEAD')==old['emulator']['commit']
assert sha(emulator/'cuzebox')==old['emulator']['binary_sha256']
assert not dest.exists();dest.mkdir()
def copy(path,rel):
 target=dest/rel;target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(path,target)
for path in (rom,n/'JOUST78.elf',n/'JOUST78.hex',n/'JOUST78.map',n/'size.txt',n/'sram_budget.txt',n/'video_config.h',n/'network-source-sha256.txt',n/'spawn_preview.png',n/'maxpool_preview.png',n/'packrom.log',n/'gameinfo.properties',n/'JOUST-DATA.bin'):copy(path,path.name)
for name in ('video','parity','room','audio','no-spi','attract','synth','offline','build','plan','reserve-only'):
 copy(Path('/tmp/joust155-'+name+'.log'),name+'.log')
copy(base/'cuex-build.log','cuex-build.log')
copy(n/'iteration284-verification.json','baseline154-verification.json')
for path in (n/'plan155').iterdir():
 if path.is_file():copy(path,Path('plan155')/path.name)
for folder in ('room155','plan155-parity','attract155','audio155','audio155-no-spi'):
 copy(n/folder/'result.json',folder+'-result.json')
 for scopes in (n/folder).glob('*/synth-scopes.json'):copy(scopes,folder+'-'+scopes.parent.name+'-synth-scopes.json')
copy(n/'plan155-parity/states.bin','parity-input-states.bin')
for path in (n/'kernel').rglob('*'):
 if path.is_file():copy(path,Path('kernel')/path.relative_to(n/'kernel'))
for name in cases:copy(n/(name+'_video_check.txt'),Path('video')/(name+'_video_check.txt'))
for name in synth_cases:copy(synth/(name+'_video_check.txt'),'synth-'+name+'-video.txt')
extra={ROOT/name for name in ('AGENTS.md','HANDOFF.md','README.md','default/Makefile','kernel/videoMode13/videoMode13.c','kernel/uzeboxVideoEngine.c','tools/check_native_video.py','tests/native_video_headless.c','tests/native_blit_test.c','tools/check_object_plan.py','tests/native_object_plan_avr.c','docs/iteration_285_sprite_admission.md')}
extra.update(ROOT.glob('tools/*155*.py'))
# Preserve the executed harnesses and their local imports with this build.
extra.update(ROOT/'tools'/name for name in ('check_joust_room.py','check_joust_attract.py','check_audio_runtime.py','check_packed_state_parity.py','controller8.py','emulator_api.py','stack_probe.py','joust_ram_layout.py','rip_7800_gfx.py'))
extra.add(ROOT/'tests/port_parity.c')
for path in sorted(set(inputs)|extra):copy(path,Path('source')/path.relative_to(ROOT))
copy(ROOT/'default/audio-complete/JOUST.SFX','audio/JOUST.SFX')
limit=read(n/'score_value123-service-limitation.json');copy(n/'score_value123-service-limitation.json','score-service-limitation.json')
assert not any(p.suffix.lower() in ('.key','.crt','.pem','.p12','.pfx','.zip') for p in dest.rglob('*') if p.is_file())
report=dict(build=155,published=False,rom_sha256=rom_sha,program_bytes=program,flash_free=61440-program,ram_tiles=62,fixed_sram=1935,stack_available=177,required_stack_reserve=176,required_test_guard=16,game_state_bytes=972,peak_stack=max([m['stack'] for m in metrics]+[q['peak_stack'] for q in probes]),minimum_untouched_stack=min([m['guard'] for m in metrics]+[q['untouched_stack'] for q in probes]),emulator=old['emulator'],baseline154_archive_verified=True,source_provenance_verified=True,changed_production_inputs=changed,shared_kernel_hashes_unchanged=old['shared_kernel_hashes_unchanged'],admission_comparison=comparison,estimated_budget_lines=62,traversal_continues_after_estimate_rejection=True,units={'object_plan':plan},paired=paired,native_parity=parity,attract=attract,audio=audio,no_spi_audio=no_spi,metrics=metrics,video_fields=sum(m['fields'] for m in metrics),minimum_visible_lead_cycles=min(m['lead_cycles'] for m in metrics),worst_prepare=max(m['prepare'] for m in metrics),worst_compositor=max(m['compositor'] for m in metrics),packrom_dependency=True,single_uze=True,hardware_tested=False)
report['evidence_sha256']={str(p.relative_to(dest)):sha(p) for p in sorted(dest.rglob('*')) if p.is_file()}
(n/'iteration285-verification.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','video_fields','minimum_visible_lead_cycles','peak_stack','admission_comparison')},indent=2))
