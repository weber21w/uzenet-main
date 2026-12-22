"""Audit build 141 and archive the final ROM, fixtures, logs and source snapshot."""
from pathlib import Path
import argparse,hashlib,json,re,shutil,subprocess,textwrap
from types import SimpleNamespace
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--emulator',type=Path,required=True);p.add_argument('--shared-kernel',type=Path,required=True);a=p.parse_args()
n=ROOT/'default/native';base=n/'iteration270-build140';dest=n/'iteration271-build141'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
read=lambda p:json.loads(p.read_text())
old=read(n/'iteration270-verification.json')
assert {str(p.relative_to(base)) for p in base.rglob('*') if p.is_file()}==set(old['evidence_sha256'])
for rel,want in old['evidence_sha256'].items():assert sha(base/rel)==want,rel
assert sha(base/'JOUST78.UZE')==old['rom_sha256']
for rel,want in old['shared_kernel_hashes_unchanged'].items():assert sha(a.shared_kernel/rel)==want,rel
for rel in ('kernel/uzeboxCore.c','kernel/uzeboxVideoEngine.c','kernel/videoMode13/videoMode13.c','joust_net.c'):
 assert sha(ROOT/rel)==sha(base/'source'/rel),rel
before=(base/'source/src/ram.c').read_text() if (base/'source/src/ram.c').exists() else None
# Reconstruct the normalized pre-conversion source and verify it against the
# complete build-140 provenance digest, which includes every source input.
assert before is None
guard='#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || defined(JOUST_C_PACKED_RAM_WRITER_REFERENCE)\n'
source=(ROOT/'src/ram.c').read_text();ref=(ROOT/'docs/reference/packed_ram_writer.c.txt').read_text().split('*/\n',1)[1]
assert guard+ref+'#endif' in source
assert source.count('JoustWritePackedRam(u16 addr,u8 value)')==1
original=source.replace(guard,'').replace(ref+'#endif',ref.rstrip('\n'))
assert original==(ROOT/'docs/reference/packed_ram_build140.c.txt').read_text()
def provenance(build_source,overrides):
 block=build_source[build_source.index('        inputs=[ROOT/'):build_source.index('        for source in inputs:')]
 ctx=dict(ROOT=ROOT,args=SimpleNamespace(kernel=ROOT/'kernel',uzenet_firmware=ROOT/'firmware-client'))
 exec(textwrap.dedent(block),ctx)
 h=hashlib.sha256(b'Joust v1 development source provenance\0')
 for path in ctx['inputs']:h.update(overrides.get(path,path.read_bytes()).replace(b'\r\n',b'\n'))
 h.update((ROOT/'default/audio-complete/JOUST.SFX').read_bytes());h.update(str((184,38)).encode())
 return h.hexdigest(),ctx['inputs']
old_build=(base/'source/tools/build_native.py').read_bytes()
old_digest,_=provenance(old_build.decode(),{ROOT/'src/ram.c':original.encode(),ROOT/'tools/build_native.py':old_build})
assert old_digest==(base/'network-source-sha256.txt').read_text().strip()
current_digest,provenance_inputs=provenance((ROOT/'tools/build_native.py').read_text(),{})
assert current_digest==(n/'network-source-sha256.txt').read_text().strip()
rom=ROOT/'default/JOUST78.UZE';image=rom.read_bytes();digest=sha(rom)
assert len(image)==187904 and image[61952:]==(base/'JOUST78.UZE').read_bytes()[61952:]
program=0;offset=0
for line in (n/'JOUST78.hex').read_text().splitlines():
 r=bytes.fromhex(line[1:]);size=r[0];addr=int.from_bytes(r[1:3],'big')
 if r[3]==4:offset=int.from_bytes(r[4:6],'big')<<16
 if r[3]==0:
  assert image[512+offset+addr:512+offset+addr+size]==r[4:4+size];program+=size
assert program==60884
assert all(s in (n/'sram_budget.txt').read_text() for s in ('Fixed SRAM: 2000','RAM tiles: 60','Stack space: 176','Required stack reserve: 176'))
assert '141' in (n/'kernel/joust_network_compat.h').read_text()
compiler=subprocess.check_output(['avr-gcc','--version'],text=True).splitlines()[0];assert '7.3.0' in compiler
def nm(path,sizes=False):
 return {v[-1]:int(v[1 if sizes else 0],16) for l in subprocess.check_output(['avr-nm',*(['-S'] if sizes else ['-n']),str(path)],text=True).splitlines() if len(v:=l.split())==(4 if sizes else 3)}
elf=n/'JOUST78.elf';sym=nm(elf);sizes=nm(elf,True);bs=nm(base/'JOUST78.elf',True)
assert sizes['JoustWritePackedRam']==86 and bs['JoustWritePackedRam']==106
for name,size in dict(JoustReadPackedRam=32,JoustNet_Pump=970,JoustNet_Stop=296,JoustNet_Start=168,WaitVsync=30,UartReadChar=38,SetPalette=38,SetPaletteColor=26,PaletteEncodingTable=226,JoustPackedWriteCode=70,ram=1037).items():
 assert sizes[name]==bs[name]==size,(name,sizes.get(name),bs.get(name))
assert {k:(bs[k],sizes[k]) for k in sizes.keys()&bs.keys() if bs[k]!=sizes[k]}=={'JoustWritePackedRam':(106,86),'UpdateDLWithBackgroundSprites':(156,166)}
assert not any(k.startswith(('RefWriter','writer_')) for k in sym)
assert sym['sprites']==sym['ram_tiles']+60*32-152
def disasm(path,at,size):return subprocess.check_output(['avr-objdump','-d',f'--start-address={at}',f'--stop-address={at+size}',str(path)],text=True)
dis=disasm(elf,sym['JoustWritePackedRam'],86)
background=disasm(elf,sym['UpdateDLWithBackgroundSprites'],166)
assert len(re.findall(r'\bcall.*<JoustWritePackedRam>',background))==5
assert len(re.findall(r'\brcall.*<JoustWritePackedRam>',background))==1
assert len(re.findall(r'\bpush\s+r22',dis))==len(re.findall(r'\bpop\s+r22',dis))==1
assert not re.search(r'\t(?:cli|sei)\s*$',dis,re.M) and '<JoustPackedWriteCode>' in dis and '<JoustRam_Translate>' in dis
for name in ('JoustNet_Pump','JoustNet_Stop'):assert re.search(r'rcall.*<UartReadChar>',disasm(elf,sym[name],sizes[name]))
emulator=a.emulator.resolve();git=lambda *args:subprocess.check_output(['git','-C',str(emulator),*args],text=True).strip()
assert not git('status','--porcelain')
assert git('remote','get-url','origin')=='https://github.com/weber21w/cuzebox-ex.git'
head=git('ls-remote','origin','HEAD').split()[0]
assert git('rev-parse','HEAD')==head==old['emulator']['commit']
assert sha(emulator/'cuzebox')==old['emulator']['binary_sha256']
assert all(s in (base/'cuex-build.log').read_text() for s in ('-DENABLE_OPENSSL=1','-DFLAG_AVR_TIMER1_CLOCK=1','-DFLAG_AVR_GPIO=1'))
unit_dir=n/'writer141-final-unit';unit=read(unit_dir/'packed-writer141-assembly.json')
assert unit['cases']==393216 and unit['game_ram_bytes']==1037
assert all(v for k,v in unit.items() if k not in ('cases','game_ram_bytes','batches'))
assert len(unit['batches'])==48 and all(t['asm_max']<=t['c_max'] for t in unit['batches'])
audit=[];unit_elfs=sorted(unit_dir.glob('writer*.elf'));assert len(unit_elfs)==48
for fixture in unit_elfs:
 us=nm(fixture);uz=nm(fixture,True);assert uz['storage']==uz['after']==1039
 data=fixture.with_suffix('.sram').read_bytes();assert len(data)==4096
 at=lambda name:us[name]&4095
 mode,part=map(int,fixture.stem[6:].split('_'));c=(part+1)*8192-1
 assert data[at('writer_result')]==165 and data[at('writer_error')]==data[at('writer_zero')]==0
 assert int.from_bytes(data[at('writer_case'):at('writer_case')+4],'little')==c+1
 if mode:
  flags=c>>8;value=c&255;bases=[0xf3,0x2272,0x14a,0x233a,0x202e];counts=[10,25,10,25,10]
  slot=(flags+value)%counts[mode-1];target=1001+slot
  shift=[0,1,2,3,5][mode-1];mask=1 if mode<4 else 3
  bits=value&1 if mode<4 else (value&1)|((value>>6)&2)
  result=(flags&~(mask<<shift))|(bits<<shift)
 else:
  addr=c;flags=(c*73+(c>>8))&255;value=(c*137+(c>>8))&255
  target=addr%1037;result=value
 expected=bytearray([105])*1039;expected[target+1]=result
 assert data[at('storage'):at('storage')+1039]==data[at('after'):at('after')+1039]==expected,fixture.name
 audit.append(dict(fixture=fixture.stem,completed=c+1,result=165,full_guarded_ram_verified=True))
paired=read(n/'room141-final/result.json');attract=read(n/'attract141-final/result.json');audio=read(n/'audio141-final/result.json');no_spi=read(n/'audio141-final-no-spi/result.json');parity=read(n/'writer141-final-parity/result.json')
assert paired['rom_sha256']==attract['rom_sha256']==parity['rom_sha256']==digest
assert paired['matched_states']>=120 and paired['prediction_shared_state_unchanged'] and paired['back_quit_menu'] and paired['host_progress_preserved']
assert all(all(row) for row in paired['both_seat_reentry']) and all(paired['quit']) and all(paired['prediction_steps']) and all(paired['prediction_moving_steps']) and paired['uart_errors']==0
assert attract['two_ai_players'] and attract['wave']==20 and attract['peak_birds']>=8
assert all(attract[k] for k in ('both_players_move','p2_button_exits','timed_exit','normal_game_starts_wave1','sd_untouched','eeprom_untouched'))
assert audio['True']['backend']==1 and audio['False']['backend']==2 and audio['synth_effects_checked']==19
assert no_spi['True']['backend']==no_spi['False']['backend']==2 and no_spi['synth_effects_checked']==19
assert no_spi['True']['status']==3 and no_spi['False']['status']==1
assert all(no_spi[k]['audio_enabled'] and no_spi[k]['fallback_game_started'] for k in ('True','False'))
assert parity['updates']==384 and parity['fixtures']==96 and parity['mismatches']==0 and parity['full_physical_game_ram_compared']
assert parity['canonical_bytes']==1173 and parity['current_ram_bytes']==parity['baseline_ram_bytes']==1037
probes=[attract,*paired['stack_probes'],audio['True'],audio['False'],no_spi['True'],no_spi['False'],*parity['stack_probes']]
for q in probes:assert q['stack_guard']==16 and q['stack_available']==176 and q['untouched_stack']>=16 and q['peak_stack']+q['untouched_stack']==176
cases='chat maxpool normal crowded dense offsets large battle landing hazards tenbirds groundbirds spawn menu priority score title attract'.split();metrics=[]
for folder,backend,names in ((n,'spi',cases),(Path('/tmp/joust141-final-synth'),'synth',['maxpool'])):
 log=Path('/tmp/joust141-'+('video' if backend=='spi' else 'synth')+'-final.log').read_text()
 for name in names:
  s=(folder/(name+'_video_check.txt')).read_text()
  assert 'bad_sync_frames=0 compositor_overruns=0' in s and 'pace_misses=0' in s and 'logic-field image-hold failures=0' in s
  assert name+' source-sprite reference: 0 mismatches' in log
  metrics.append(dict(scene=name,backend=backend,fields=int(re.search(r'frames=(\d+) bad_sync',s)[1]),prepare=int(re.search(r'prepare cycles max=(\d+)',s)[1]),compositor=int(re.search(r'elapsed_cycles=\d+\.\.(\d+)',s)[1]),stack=int(re.search(r'stack high-water=(\d+)',s)[1]),guard=int(re.search(r'untouched_guard=(\d+)',s)[1])))
 assert '60 additional sprite cells; all slots 0..59 referenced' in log
assert sum(m['fields'] for m in metrics)==9220 and min(m['guard'] for m in metrics)>=16
assert Path('/tmp/joust141-final-offline/JOUST78.elf').exists()
assert 'Native build: /tmp/joust141-final-offline/JOUST78.hex' in Path('/tmp/joust141-offline-final.log').read_text()
assert not dest.exists(),dest
dest.mkdir()
def copy(path,rel):
 target=dest/rel;target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(path,target)
for path in (rom,elf,n/'JOUST78.hex',n/'JOUST78.map',n/'size.txt',n/'sram_budget.txt',n/'video_config.h',n/'network-source-sha256.txt',n/'maxpool_preview.png',n/'attract_preview.png'):copy(path,path.name)
for name in ('build','video','attract','room','synth','audio','unit','parity','no-spi','offline'):copy(Path('/tmp/joust141-'+name+'-final.log'),name+'.log')
copy(base/'cuex-build.log','cuex-build.log');copy(n/'iteration270-verification.json','baseline140-verification.json')
for folder in ('room141-final','attract141-final','audio141-final','audio141-final-no-spi','writer141-final-parity'):
 copy(n/folder/'result.json',folder+'-result.json')
 for scopes in (n/folder).glob('*/synth-scopes.json'):
  assert len(read(scopes))==19;copy(scopes,folder+'-'+scopes.parent.name+'-synth-scopes.json')
copy(n/'writer141-final-parity/states.bin','parity-input-states.bin')
for path in sorted(unit_dir.iterdir()):
 if path.suffix in ('.elf','.hex','.sram','.c','.json'):copy(path,Path('unit')/path.name)
(dest/'native-machine-result-audit.json').write_text(json.dumps(audit,indent=2)+'\n')
(dest/'packed-writer-disassembly.txt').write_text(dis)
(dest/'background-writer-calls-disassembly.txt').write_text(background)
baddr=nm(base/'JOUST78.elf');(dest/'baseline140-packed-writer-disassembly.txt').write_text(disasm(base/'JOUST78.elf',baddr['JoustWritePackedRam'],106))
sources=[str(path.relative_to(base/'source')) for path in (base/'source').rglob('*') if path.is_file()]
sources+='src/ram.c tools/native_packed_ram_writer_avr.S tests/native_packed_ram_writer_avr.c tools/check_packed_ram_writer_assembly.py tools/check_packed_writer_rom_parity.py tools/finalize_packed_writer141.py docs/reference/packed_ram_writer.c.txt docs/reference/packed_ram_build140.c.txt docs/iteration_271_packed_ram_writer_assembly.md include/joust7800_packed_flags.h'.split()
sources += [str(path.relative_to(ROOT)) for path in provenance_inputs]
for rel in sorted(set(sources)):copy(ROOT/rel,Path('source')/rel)
copy(ROOT/'default/audio-complete/JOUST.SFX','JOUST.SFX')
limit=read(n/'score_value123-service-limitation.json');assert not limit['authenticated_scores_verified'] and limit['weak_hook_returns_zero'] and limit['adapter_has_no_score_override']
assert sha(emulator/'third_party/uzenet/src/un_endpoint.c')==limit['endpoint_sha256']
copy(n/'score_value123-service-limitation.json','score-service-limitation.json')
assert not any(p.suffix.lower() in ('.key','.crt','.pem','.p12','.pfx','.zip') for p in dest.rglob('*') if p.is_file())
report=dict(build=141,published=False,rom_sha256=digest,program_bytes=program,flash_free=61440-program,flash_saved_this_build=old['program_bytes']-program,compiler=compiler,ram_tiles=60,fixed_sram=2000,stack_available=176,required_stack_reserve=176,required_test_guard=16,game_state_bytes=1037,room_payload_bytes=1040,ram_saved_this_build=0,tiles_added_this_build=0,emulator=old['emulator'],baseline140_archive_verified=True,baseline140_sha256=old['rom_sha256'],baseline140_manifest_sha256=sha(n/'iteration270-verification.json'),packed_writer=unit,packed_writer_asm_bytes=86,packed_writer_c_bytes_removed=106,packed_writer_local_stack_bytes=1,packed_reader_c_bytes_remaining=32,native_unit_layouts_verified=48,native_unit_machine_results_verified=48,private_kernel_unchanged=True,private_kernel_uart_source_sha256=sha(ROOT/'kernel/uzeboxCore.c'),private_kernel_engine_source_sha256=sha(ROOT/'kernel/uzeboxVideoEngine.c'),private_kernel_mode_source_sha256=sha(ROOT/'kernel/videoMode13/videoMode13.c'),shared_kernel_hashes_unchanged=old['shared_kernel_hashes_unchanged'],shared_firmware_edited=False,paired=paired,attract=attract,audio=audio,no_spi_audio=no_spi,native_parity=parity,metrics=metrics,video_fields=sum(m['fields'] for m in metrics),worst_prepare=max(m['prepare'] for m in metrics),worst_compositor=max(m['compositor'] for m in metrics),peak_stack=max([m['stack'] for m in metrics]+[q['peak_stack'] for q in probes]),minimum_untouched_stack=min([m['guard'] for m in metrics]+[q['untouched_stack'] for q in probes]),full_pool_source_pixel_verified=True,appended_audio_and_scores_unchanged=True,offline_build_passed=True,score_service_limitation=limit,live_tls_current_build_not_retested=True,online_leaderboard_ui_enabled=False,hardware_tested=False)
report['evidence_sha256']={str(p.relative_to(dest)):sha(p) for p in sorted(dest.rglob('*')) if p.is_file()}
(n/'iteration271-verification.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','flash_free','video_fields','worst_prepare','worst_compositor','peak_stack','minimum_untouched_stack')},indent=2))
