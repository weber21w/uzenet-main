"""Audit and archive local build 140 after its Linux/CUEX verification runs."""
from pathlib import Path
import argparse
import hashlib
import json
import re
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
p = argparse.ArgumentParser()
p.add_argument('--emulator', type=Path, required=True)
p.add_argument('--shared-kernel', type=Path, required=True)
p.add_argument('--logs', type=Path, default=Path('/tmp'))
p.add_argument('--synth-build-dir', type=Path, default=Path('/tmp/joust140-final-synth'))
p.add_argument('--offline-build-dir', type=Path, default=Path('/tmp/joust140-final-offline'))
p.add_argument('--baseline-rom', type=Path, default=ROOT/'default/native/iteration269-build139/JOUST78.UZE')
a = p.parse_args()
n = ROOT/'default/native'
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
read = lambda path: json.loads(path.read_text())
rom = ROOT/'default/JOUST78.UZE'
digest = sha(rom)
paired = read(n/'room140-final/result.json')
score_limit = read(n/'score_value123-service-limitation.json')
assert not score_limit['authenticated_scores_verified'] and score_limit['weak_hook_returns_zero'] and score_limit['adapter_has_no_score_override']
attract = read(n/'attract140-final/result.json')
audio = read(n/'audio140-final/result.json')
unit = read(a.baseline_rom.parent/'score-requests131-assembly.json')
flags=read(a.baseline_rom.parent/'packed-flags133-assembly.json')
code_test=read(a.baseline_rom.parent/'packed-code133-assembly.json')
parity=read(n/'rx140-final-parity/result.json')
lives_baseline=read(a.baseline_rom.parent/'hud-lives134-assembly.json')
lives=read(a.baseline_rom.parent/'hud-lives135-assembly.json')
digits=read(a.baseline_rom.parent/'hud-score-digits135-assembly.json')
popup=read(a.baseline_rom.parent/'score-popup136-assembly.json')
startup=read(a.baseline_rom.parent/'net-start137-assembly.json')
wait=read(a.baseline_rom.parent/'wait-vsync138-assembly.json')
palette=read(a.baseline_rom.parent/'palette139-assembly.json')
rx=read(n/'rx140-final-unit/uart-rx140-assembly.json')
hud=read(a.baseline_rom.parent/'compact-hud133-assembly.json')
wave=read(a.baseline_rom.parent/'compact-wave133-assembly.json')
no_spi=read(n/'audio140-final-no-spi/result.json')
control = read(a.baseline_rom.parent/'object-control82-assembly.json')
live = read(a.baseline_rom.parent/'auto-tls128.json')
old_live_digest=read(n/'iteration258-verification.json')['rom_sha256']
converter = read(n/'iteration269-build139/score_value123-assembly.json')
assert unit['cases']==466944 and all(v for k,v in unit.items() if k not in ('cases','timing'))
assert all(t['asm_max']<=t['c_max'] for t in unit['batches'])
assert control['total_cases']==290816 and control['workspace_alias_addresses_equal'] and control['workspace_alias_calls']
assert live['rom_sha256']==old_live_digest and live['authorized_link_pong'] and live['server_and_hostname_verified']
assert live['client_key_matches'] and live['credentials_outside_repository']
assert not live['rooms_created'] and not live['scores_submitted']
assert len(live['saved_ssl_boots'])==2
for boot in live['saved_ssl_boots']:
    assert boot['ssl_link']['host']=='uzenet.us' and boot['ssl_link']['port']==34567 and boot['ssl_link']['type']&256
    assert boot['ssl_link']['open'] and boot['ssl_link']['state']==5 and boot['ssl_link']['error']==0
    assert boot['transparent_mode'] and boot['uart_errors']==0 and boot['network_phase']==0
assert converter['cases']==2401408 and converter['both_seats_exhaustive']
assert (a.offline_build_dir/'JOUST78.elf').exists()
assert paired['rom_sha256']==attract['rom_sha256']==digest
assert paired['matched_states']>=120 and paired['prediction_shared_state_unchanged']
assert paired['back_quit_menu'] and paired['host_progress_preserved']
assert all(all(row) for row in paired['both_seat_reentry'])
assert all(paired['quit']) and all(paired['prediction_steps']) and all(paired['prediction_moving_steps'])
assert paired['uart_errors']==0 and paired['stack_guard']==16
assert attract['two_ai_players'] and attract['wave']==20 and attract['peak_birds']>=8
assert all(attract[k] for k in ('both_players_move','p2_button_exits','timed_exit','normal_game_starts_wave1','sd_untouched','eeprom_untouched'))
assert audio['True']['backend']==1 and audio['False']['backend']==2 and audio['synth_effects_checked']==19
probes = [no_spi['True'],no_spi['False'],attract, *paired['stack_probes'], audio['True'], audio['False']]
for probe in probes:
    assert probe['stack_measured_from_main'] and probe['stack_guard']==16 and probe['stack_available']==176
    assert probe['untouched_stack']>=16 and probe['peak_stack']+probe['untouched_stack']==176
old = read(n/'iteration269-verification.json')
assert sha(a.baseline_rom)==old['rom_sha256']
for rel,expected in old['evidence_sha256'].items():
    assert sha(a.baseline_rom.parent/rel)==expected,rel
for name, want in old['shared_kernel_hashes_unchanged'].items():
    assert sha(a.shared_kernel/name)==want
image = rom.read_bytes()
assert image[61952:]==(n/'iteration269-build139/JOUST78.UZE').read_bytes()[61952:]
program = 0
base = 0
for line in (n/'JOUST78.hex').read_text().splitlines():
    record = bytes.fromhex(line[1:])
    count = record[0]
    address = int.from_bytes(record[1:3], 'big')
    if record[3]==4:
        base = int.from_bytes(record[4:6], 'big')<<16
    if record[3]==0:
        assert image[512+base+address:512+base+address+count]==record[4:4+count]
        program += count
assert program==60894 and len(image)==187904
assert all(s in (n/'sram_budget.txt').read_text() for s in ('Fixed SRAM: 2000','RAM tiles: 60','Stack space: 176'))
assert '140' in (n/'kernel/joust_network_compat.h').read_text()
cases = 'chat maxpool normal crowded dense offsets large battle landing hazards tenbirds groundbirds spawn menu priority score title attract'.split()
metrics = []
for folder, backend, names in ((n,'spi',cases),(a.synth_build_dir,'synth',['maxpool'])):
    log = (a.logs/('joust140-'+('video' if backend=='spi' else 'synth')+'-final.log')).read_text()
    for name in names:
        text = (folder/(name+'_video_check.txt')).read_text()
        assert 'bad_sync_frames=0 compositor_overruns=0' in text
        assert 'pace_misses=0' in text and 'logic-field image-hold failures=0' in text
        assert name+' source-sprite reference: 0 mismatches' in log
        metrics.append(dict(scene=name,backend=backend,fields=int(re.search(r'frames=(\d+) bad_sync',text)[1]),
                            prepare=int(re.search(r'prepare cycles max=(\d+)',text)[1]),
                            compositor=int(re.search(r'elapsed_cycles=\d+\.\.(\d+)',text)[1]),
                            stack=int(re.search(r'stack high-water=(\d+)',text)[1]),
                            guard=int(re.search(r'untouched_guard=(\d+)',text)[1])))
    assert '60 additional sprite cells; all slots 0..59 referenced' in log
assert min(m['guard'] for m in metrics)>=16
emulator = a.emulator.resolve()
git = lambda *args: subprocess.check_output(['git','-C',str(emulator),*args],text=True).strip()
assert not git('status','--porcelain')
assert git('remote','get-url','origin')=='https://github.com/weber21w/cuzebox-ex.git'
remote_head = git('ls-remote','origin','HEAD').split()[0]
assert git('rev-parse','HEAD')==remote_head==old['emulator']['commit']
cuex_build_log = n/'iteration269-build139/cuex-build.log'
assert sha(emulator/'cuzebox')==old['emulator']['binary_sha256']==live['emulator_sha256']
assert sha(emulator/'third_party/uzenet/src/un_endpoint.c')==score_limit['endpoint_sha256']
cuex_log = cuex_build_log.read_text()
assert all(flag in cuex_log for flag in ('-DENABLE_OPENSSL=1','-DFLAG_AVR_TIMER1_CLOCK=1','-DFLAG_AVR_GPIO=1'))
symbols = {v[3]:int(v[1],16) for line in subprocess.check_output(['avr-nm','-S',str(n/'JOUST78.elf')],text=True).splitlines() if len(v:=line.split())==4}
assert symbols['JoustNet_ScoreFetchReply']==154 and symbols['JoustNet_ScoreOpen']==46 and symbols['JoustNet_ScoreReplyHead']==128 and symbols['JoustScores_Observe']==186 and symbols['JoustNet_ScoreValue']==88 and symbols['JoustNet_EarlyReply']==90 and symbols['JoustNet_RoomReply']==184 and symbols['JoustNet_JoinEntry']==70 and symbols['JoustNet_Complete']==250 and symbols['JoustNet_Pump']==970 and symbols['JoustNet_ScoreRequests']==354
addresses = {v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(n/'JOUST78.elf')],text=True).splitlines() if len(v:=line.split())==3}
converter_at=addresses['JoustNet_ScoreValue']
baseline_symbols={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(a.baseline_rom.parent/'JOUST78.elf')],text=True).splitlines() if len(v:=line.split())==3}
baseline_at=baseline_symbols['JoustNet_ScoreValue']
def instruction_names(elf,at,size):
    dis=subprocess.check_output(['avr-objdump','-d',f'--start-address={at}',f'--stop-address={at+size}',str(elf)],text=True)
    return re.findall(r'^\s*[0-9a-f]+:\s+(?:[0-9a-f]{2}\s+)+([a-z]+)',dis,re.M)
assert instruction_names(n/'JOUST78.elf',converter_at,88)==instruction_names(a.baseline_rom.parent/'JOUST78.elf',baseline_at,88)
assert all(symbols[name]==size for name,size in dict(JoustNet_Status=8,JoustNet_Seat=8,JoustNet_Reason=6,JoustNet_Seed=10,JoustNet_Players=8,JoustNet_Name=26,JoustNet_Stalled=56).items())
assert addresses['JoustNet_Workspace']==addresses['JoustScores_Data']==addresses['JoustBorrowWorkspace']
assert symbols['JoustNet_Begin']==34 and symbols['JoustNet_End']==28
assert symbols['JoustScores_LocalBegin']==40 and symbols['um_write']==40
assert symbols['uart_tx_buf']==4 and symbols['uart_tx_head']==symbols['uart_tx_tail']==1
assert not any(name.startswith('UartSendChar') for name in addresses)
old_source=(a.baseline_rom.parent/'source/joust_net.c').read_text()
adapter='u8 um_write(u8 byte){return UartSendChar(byte)==0;}'
assert 'JoustNet_ScoreRequests(time);' in old_source
ref=(ROOT/'docs/reference/network_score_requests.c.txt').read_text().split('void JoustNet_ScoreRequests(u16 time){\n',1)[1].rsplit('\n}',1)[0]
assert ref in (n/'iteration260-build130/source/joust_net.c').read_text()
old_kernel=(a.baseline_rom.parent/'source/kernel/uzeboxCore.c').read_text()
new_kernel=(ROOT/'kernel/uzeboxCore.c').read_text()
tail_declaration='/* Keep this exported byte beside the session byte, before kernel alignment. */\n\tvolatile u8 uart_rx_tail __attribute__((nocommon));'
rx_guard='#if defined(__AVR__) && JOUST_NATIVE_VIDEO\ntypedef char JoustRxRingABI[(UART_RX_BUFFER_SIZE==32)?1:-1];\n#endif\n#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || defined(JOUST_C_UART_RX_REFERENCE)\n'
assert new_kernel.replace(rx_guard,'').replace('#endif\n\n\tvoid InitUartRxBuffer','\n\tvoid InitUartRxBuffer')==old_kernel
assert (ROOT/'docs/reference/uart_rx_reader.c.txt').read_text().split('*/\n',1)[1] in old_kernel
assert rx_guard in (n/'kernel/uzeboxCore.c').read_text()
uart_irq=(n/'kernel/joust_audio_uart.inc').read_text()
assert 'uart_rx_tail' not in uart_irq and 'uart_rx_head' in uart_irq and 'uart_rx_buf' in uart_irq
engine=(ROOT/'kernel/uzeboxVideoEngine.c').read_text()
assert sha(ROOT/'kernel/uzeboxVideoEngine.c')==sha(n/'kernel/uzeboxVideoEngine.c')
baseline_engine=(a.baseline_rom.parent/'baseline137-engine.c.txt').read_text()
guard='#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || defined(JOUST_C_WAIT_VSYNC_REFERENCE)\n'
assert engine.replace(guard,'').replace('#endif\n\nextern volatile u8 sync_phase;','\nextern volatile u8 sync_phase;')==baseline_engine
assert (ROOT/'docs/reference/kernel_wait_vsync.c.txt').read_text().split('*/\n',1)[1].strip() in baseline_engine
assert 'RefScoreRequests' not in addresses
assert 'JoustNet_ScoreRequests(time);' in (ROOT/'joust_net.c').read_text()
kernel=(ROOT/'kernel/uzeboxCore.c').read_text()
start=kernel.index('\ts8 UartSendChar(u8 data){');stop=kernel.index('\n\tvoid InitUartTxBuffer()',start)
assert (ROOT/'docs/reference/uart_tx_adapter.c.txt').read_text().split('*/\n',1)[1]==adapter+'\n'+kernel[start:stop].strip()+'\n'
at=addresses['um_write'];code=image[512+at:512+at+40]
head=addresses['uart_tx_head']&65535;tail=addresses['uart_tx_tail']&65535
assert code[:4]==bytes((0x90,0x91,head&255,head>>8))
assert code[8:12]==bytes((0x20,0x91,tail&255,tail>>8))
assert code[16:20]==bytes((0xe0,0x91,head&255,head>>8))
assert code[26:28]==bytes.fromhex('8083')
assert code[28:32]==bytes((0x90,0x93,head&255,head>>8))
assert code[32:]==bytes.fromhex('81e0089588270895')
uart_disasm=subprocess.check_output(['avr-objdump','-d',f'--start-address={at}',f'--stop-address={at+40}',str(n/'JOUST78.elf')],text=True)
mnemonics=re.findall(r'^\s*[0-9a-f]+:\s+(?:[0-9a-f]{2}\s+)+([a-z]+)',uart_disasm,re.M)
assert mnemonics=='lds inc andi lds cp breq lds ldi subi sbci st sts ldi ret eor ret'.split(),mnemonics
assert 'JoustScores_Close' not in addresses and 'JoustScores_Board' not in addresses
assert '#define JOUST_ONLINE_LEADERBOARD_UI 0' in (ROOT/'joust_frontend.h').read_text()
borrow_at=addresses['JoustBorrowWorkspace'];old_borrow=baseline_symbols['JoustBorrowWorkspace']
assert symbols['JoustBorrowWorkspace']==46
assert instruction_names(n/'JOUST78.elf',borrow_at,46)==instruction_names(a.baseline_rom.parent/'JOUST78.elf',old_borrow,46)
marker = addresses['joust_network_step_done']
assert addresses['JoustNet_Complete']<=marker<addresses['JoustNet_Complete']+250
assert image[512+marker:514+marker]==bytes(2)
assert symbols['UpdatePlayerLivesDisplayed']==72
ref_lives=(ROOT/'docs/reference/hud_lives.c.txt').read_text().split('*/\n',1)[1].strip()
assert ref_lives in (a.baseline_rom.parent/'source/src/hud_messages.c').read_text()
for name in ('HudPlayerLifeIconCharLUT','HudPlayerLivesStartXOffsetLUT'):
    pattern=r'static const u8 '+name+r'\[2\].*?= \{([^}]+)\}'
    assert re.search(pattern,(ROOT/'src/hud_messages.c').read_text())[1]==re.search(pattern,(a.baseline_rom.parent/'source/src/hud_messages.c').read_text())[1]
assert 'UpdateOnePlayerLivesDisplayed' not in addresses
assert not any(name in addresses for name in ('HudPlayerLifeIconCharLUT','HudPlayerLivesStartXOffsetLUT','ReferenceLives'))
assert lives['game_ram_bytes']==1037 and lives['native_packed_profile']
assert lives['cases']==139264 and all(v for k,v in lives.items() if k not in ('cases','batches'))
assert all(row['asm_max']<=row['c_max'] for row in lives['batches'])
ref_digits=(ROOT/'docs/reference/hud_score_digits.c.txt').read_text().split('*/\n',1)[1].strip()
assert ref_digits in (a.baseline_rom.parent/'source/src/hud_messages.c').read_text()
assert symbols['UpdateScoreDisplay']==112 and symbols['JoustReadPackedRam']==32
assert symbols['CreateScorePopupAtObjectLocation']==106
baseline_sizes={v[3]:int(v[1],16) for line in subprocess.check_output(['avr-nm','-S',str(a.baseline_rom.parent/'JOUST78.elf')],text=True).splitlines() if len(v:=line.split())==4}
assert baseline_sizes['UpdateScoreDisplay']==112 and baseline_sizes['JoustReadPackedRam']==32
assert baseline_sizes['CreateScorePopupAtObjectLocation']==106
assert baseline_sizes['JoustNet_Start']==symbols['JoustNet_Start']==168
assert baseline_sizes['WaitVsync']==symbols['WaitVsync']==30
assert baseline_sizes['JoustNet_Stop']==symbols['JoustNet_Stop']==296
assert baseline_sizes['SetPalette']==38 and baseline_sizes['SetPaletteColor']==26
assert symbols['SetPalette']==38 and symbols['SetPaletteColor']==26
assert symbols['PaletteEncodingTable']==baseline_sizes['PaletteEncodingTable']==226
assert baseline_sizes['UartReadChar']==46 and symbols['UartReadChar']==38
assert symbols['uart_rx_buf']==32 and symbols['uart_rx_head']==symbols['uart_rx_tail']==1
old_rx_at=baseline_symbols['UartReadChar'];old_rx_image=a.baseline_rom.read_bytes();old_rx_code=old_rx_image[512+old_rx_at:512+old_rx_at+46]
old_rx_head=baseline_symbols['uart_rx_head']&65535;old_rx_tail=baseline_symbols['uart_rx_tail']&65535
assert old_rx_code[:4]==bytes((0x90,0x91,old_rx_head&255,old_rx_head>>8))
for offset,reg in ((4,0x80),(12,0xe0),(24,0x90)):
    assert old_rx_code[offset:offset+4]==bytes((reg,0x91,old_rx_tail&255,old_rx_tail>>8))
assert not any(name in addresses for name in ('RefRead','RxInvoke','rx_result'))
rx_at=addresses['UartReadChar'];rx_code=image[512+rx_at:512+rx_at+38]
rx_head=addresses['uart_rx_head']&65535;rx_tail=addresses['uart_rx_tail']&65535;rx_buf=addresses['uart_rx_buf']&65535
assert rx_code[:4]==bytes((0x90,0x91,rx_head&255,rx_head>>8))
assert rx_code[4:8]==bytes((0xe0,0x91,rx_tail&255,rx_tail>>8))
assert rx_code[18:20]==bytes.fromhex('8081')
assert rx_code[20]&240==224 and rx_code[21]&240==80
assert ((rx_code[20]&15)|((rx_code[21]&15)<<4))==((rx_buf-1)&255)
assert rx_code[24:28]==bytes((0xe0,0x93,rx_tail&255,rx_tail>>8))
assert rx_code[28:]==bytes.fromhex('992708958fef9fef0895')
assert instruction_names(n/'JOUST78.elf',rx_at,38)=='lds lds cp breq ldi subi sbci ld subi andi sts eor ret ldi ldi ret'.split()
for name in ('JoustNet_Pump','JoustNet_Stop'):
    at=addresses[name];text=subprocess.check_output(['avr-objdump','-d',f'--start-address={at}',f'--stop-address={at+symbols[name]}',str(n/'JOUST78.elf')],text=True)
    assert re.search(r'rcall.*<UartReadChar>',text)

assert not any(name in addresses for name in ('RefPalette','RefColor'))
old_table=image[512+addresses['PaletteEncodingTable']:512+addresses['PaletteEncodingTable']+226]
base_image=a.baseline_rom.read_bytes();old_at=baseline_symbols['PaletteEncodingTable']
assert old_table==base_image[512+old_at:512+old_at+226]
video=(ROOT/'kernel/videoMode13/videoMode13.c').read_text()
baseline_video=(a.baseline_rom.parent/'baseline138-video-mode.c.txt').read_text()
palette_guard='#if defined(__AVR__) && JOUST_NATIVE_VIDEO\ntypedef char JoustPaletteABI[(EXTENDED_PALETTE==1 && MAX_PALETTE_COLORS==15 && sizeof(PaletteEncodingTable)==226)?1:-1];\n#endif\n#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || defined(JOUST_C_PALETTE_REFERENCE)\n'
assert video.replace(palette_guard,'').removesuffix('\n#endif\n')==baseline_video
assert (ROOT/'docs/reference/kernel_palette.c.txt').read_text().split('*/\n',1)[1] in baseline_video
assert palette_guard in (n/'kernel/videoMode13/videoMode13.c').read_text()
assert not any(name in addresses for name in ('RefWait',))
assert addresses['JoustNet_SessionReusable']==addresses['um_session_reusable']
assert symbols['JoustNet_SessionReusable']==1
assert not any(name in addresses for name in ('RefStart','RefInit'))
assert (ROOT/'docs/reference/network_start.c.txt').read_text().split('*/\n',1)[1].strip() in (a.baseline_rom.parent/'source/joust_net.c').read_text()
assert not any(name in addresses for name in ('ScorePopupValues','__udivmodqi4','ReferencePopup'))
ref_popup=(ROOT/'docs/reference/score_popup.c.txt').read_text().split('*/\n',1)[1].strip()
for part in ref_popup.split('\n\n',1):assert part in (a.baseline_rom.parent/'source/src/hud_messages.c').read_text()
assert not any(name in addresses for name in ('UpdateSingleScoreDisplay','AddSpaceToScoreHudString','ReferenceScoreDisplay'))
assert digits['game_ram_bytes']==1037 and digits['native_packed_profile']
machine_audit=[]
unit_elfs=sorted((n/'rx140-final-unit').glob('rx*.elf'))
assert len(unit_elfs)==11
for elf in unit_elfs:
    unit_sizes={v[3]:int(v[1],16) for line in subprocess.check_output(['avr-nm','-S',str(elf)],text=True).splitlines() if len(v:=line.split())==4}
    assert unit_sizes['game']==1039 and unit_sizes['rx']==276
    unit_addresses={v[2]:int(v[0],16)&4095 for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
    dump=elf.with_suffix('.sram').read_bytes()
    mode,part=map(int,elf.stem[2:].split('_'))
    finished=int.from_bytes(dump[unit_addresses['rx_case']:unit_addresses['rx_case']+4],'little')
    assert dump[unit_addresses['rx_result']]==165 and dump[unit_addresses['rx_error']]==dump[unit_addresses['rx_zero']]==0 and finished==(part+1)*8192
    pos=unit_addresses['game'];assert dump[pos:pos+1039]==bytes([105])*1039
    pos=unit_addresses['rx'];c=finished-1
    assert all(dump[pos+i]==((c*137+i*73)&255) for i in (*range(238),*range(272,276)))
    assert unit_addresses['uart_rx_buf']&255==240
    if mode==3:assert dump[unit_addresses['rx_irq_done']]==1
    machine_audit.append(dict(fixture=elf.stem,result=165,error=0,zero_register=0,completed_case=finished))
assert digits['cases']==466944 and all(v for k,v in digits.items() if k not in ('cases','batches'))
assert all(row['asm_max']<=row['c_max'] for row in digits['batches'])
assert popup['cases']==139264 and popup['game_ram_bytes']==1037 and popup['native_packed_profile']
assert all(v for k,v in popup.items() if k not in ('cases','batches'))
assert all(row['asm_max']<=row['c_max'] for row in popup['batches'])
assert startup['cases']==139264 and startup['game_ram_bytes']==1037 and startup['native_packed_profile']
assert all(v for k,v in startup.items() if k not in ('cases','batches'))
assert all(row['asm_max']<=row['c_max'] for row in startup['batches'])
assert wait['cases']==106641 and wait['game_ram_bytes']==1037 and wait['native_packed_profile']
assert all(v for k,v in wait.items() if k not in ('cases','batches'))
assert all(row['asm_max']<=row['c_max'] for row in wait['batches'])
assert palette['cases']==204800 and palette['game_ram_bytes']==1037 and palette['native_packed_profile']
assert all(v for k,v in palette.items() if k not in ('cases','batches'))
assert all(row['asm_max']<=row['c_max'] for row in palette['batches'])
assert rx['cases']==98304 and rx['setups']==90112 and rx['game_ram_bytes']==1037 and rx['native_packed_profile']
assert all(v for k,v in rx.items() if k not in ('cases','batches'))
assert all(row['asm_max']<=row['c_max'] for row in rx['batches'])
dest = n/'iteration270-build140'
dest.mkdir(exist_ok=True)
fixture_dest=dest/'rx-unit';fixture_dest.mkdir(exist_ok=True)
for elf in unit_elfs:
    for suffix in ('.elf','.hex','.sram'):
        path=elf.with_suffix(suffix);shutil.copy2(path,fixture_dest/path.name)
shutil.copy2(n/'rx140-final-unit/rx_reference.c',fixture_dest/'rx_reference.c')
shutil.copy2(a.baseline_rom.parent/'baseline137-engine.c.txt',dest/'baseline137-engine.c.txt')
shutil.copy2(a.baseline_rom.parent/'baseline138-video-mode.c.txt',dest/'baseline138-video-mode.c.txt')
shutil.copy2(n/'kernel/joust_audio_uart.inc',dest/'active-audio-uart.inc')
(dest/'native-machine-result-audit.json').write_text(json.dumps(dict(fixtures=11,all_completed=True,results=machine_audit),indent=2)+'\n')
for path in (rom,n/'JOUST78.elf',n/'JOUST78.hex',n/'JOUST78.map',n/'size.txt',n/'sram_budget.txt',n/'video_config.h',n/'network-source-sha256.txt',n/'maxpool_preview.png',n/'attract_preview.png'):
    shutil.copy2(path,dest/path.name)
for folder, label in (('room140-final','room140-final'),('attract140-final','attract140-final'),('audio140-final','audio140-final')):
    shutil.copy2(n/folder/'result.json',dest/(label+'-result.json'))
for name in ('build','video','attract','room','synth','audio','rx','parity','no-spi','offline'):
    shutil.copy2(a.logs/('joust140-'+name+'-final'+'.log'),dest/(name+'.log'))
shutil.copy2(cuex_build_log,dest/'cuex-build.log')
shutil.copy2(n/'iteration269-build139/baseline123-scores-attempt.log',dest/'baseline123-scores-attempt.log')
for rel in ('third_party/uzenet/src/un_endpoint.c','cu_esp_uzenet.c','cu_esp_uzenet_net.inc'):
    target=dest/'cuex-source'/rel
    target.parent.mkdir(parents=True,exist_ok=True)
    shutil.copy2(emulator/rel,target)
shutil.copy2(n/'score_value123-service-limitation.json',dest/'score-service-limitation.json')
shutil.copy2(a.baseline_rom.parent/'uart-tx130-assembly.json',dest/'uart-tx130-assembly.json')
shutil.copy2(a.baseline_rom.parent/'score-requests131-assembly.json',dest/'score-requests131-assembly.json')
shutil.copy2(a.baseline_rom.parent/'packed-flags133-assembly.json',dest/'packed-flags133-assembly.json')
shutil.copy2(a.baseline_rom.parent/'packed-code133-assembly.json',dest/'packed-code133-assembly.json')
shutil.copy2(a.baseline_rom.parent/'compact-hud133-assembly.json',dest/'compact-hud133-assembly.json')
shutil.copy2(a.baseline_rom.parent/'compact-wave133-assembly.json',dest/'compact-wave133-assembly.json')
shutil.copy2(n/'rx140-final-parity/result.json',dest/'rx140-final-parity.json')
shutil.copy2(a.baseline_rom.parent/'hud-lives134-assembly.json',dest/'hud-lives134-assembly.json')
shutil.copy2(a.baseline_rom.parent/'hud-lives135-assembly.json',dest/'hud-lives135-assembly.json')
shutil.copy2(a.baseline_rom.parent/'hud-score-digits135-assembly.json',dest/'hud-score-digits135-assembly.json')
shutil.copy2(a.baseline_rom.parent/'score-popup136-assembly.json',dest/'score-popup136-assembly.json')
shutil.copy2(a.baseline_rom.parent/'net-start137-assembly.json',dest/'net-start137-assembly.json')
shutil.copy2(a.baseline_rom.parent/'wait-vsync138-assembly.json',dest/'wait-vsync138-assembly.json')
shutil.copy2(a.baseline_rom.parent/'palette139-assembly.json',dest/'palette139-assembly.json')
shutil.copy2(n/'rx140-final-unit/uart-rx140-assembly.json',dest/'uart-rx140-assembly.json')
shutil.copy2(n/'audio140-final-no-spi/result.json',dest/'audio140-final-no-spi-result.json')
shutil.copy2(n/'rx140-final-parity/states.bin',dest/'parity-input-states.bin')
for folder in ('audio140-final','audio140-final-no-spi'):
    for boot in ('with-bl5','without-bl5'):
        scopes=n/folder/boot/'synth-scopes.json'
        if scopes.exists():
            assert len(read(scopes))==19
            shutil.copy2(scopes,dest/(folder+'-'+boot+'-synth-scopes.json'))
shutil.copy2(a.baseline_rom.parent/'score-lifecycle129-assembly.json',dest/'score-lifecycle129-assembly.json')
shutil.copy2(a.baseline_rom.parent/'barrier128-assembly.json',dest/'barrier128-assembly.json')
shutil.copy2(a.baseline_rom.parent/'object-control82-assembly.json',dest/'object-control82-assembly.json')
shutil.copy2(a.baseline_rom.parent/'auto-tls128.json',dest/'auto-tls128.json')
shutil.copy2(a.baseline_rom.parent/'cuex4-development-identity.png',dest/'cuex4-development-identity.png')
shutil.copy2(a.baseline_rom.parent/'accessors127-assembly.json',dest/'accessors127-assembly.json')
shutil.copy2(a.baseline_rom.parent/'score_fetch126-assembly.json',dest/'score_fetch126-assembly.json')
(dest/'uart-tx-disassembly.txt').write_text(uart_disasm)
for elf,table,name,count,label in [(n/'JOUST78.elf',addresses,'UartReadChar',38,'uart-rx'),(a.baseline_rom.parent/'JOUST78.elf',baseline_symbols,'UartReadChar',46,'baseline139-uart-rx')]:
    at=table[name]
    (dest/(label+'-disassembly.txt')).write_text(subprocess.check_output(['avr-objdump','-d',f'--start-address={at}',f'--stop-address={at+count}',str(elf)],text=True))
for name,length,prefix,elf,table in [('JoustNet_ScoreRequests',354,'score-requests',n/'JOUST78.elf',addresses),('JoustNet_Pump',970,'pump',n/'JOUST78.elf',addresses),('JoustNet_Pump',970,'baseline139-pump',a.baseline_rom.parent/'JOUST78.elf',baseline_symbols)]:
    loc=table[name]
    (dest/(prefix+'-disassembly.txt')).write_text(subprocess.check_output(['avr-objdump','-d',f'--start-address={loc}',f'--stop-address={loc+length}',str(elf)],text=True))
old_at=baseline_symbols['um_write']
(dest/'baseline139-uart-tx.txt').write_text(subprocess.check_output(['avr-objdump','-d',f'--start-address={old_at}',f'--stop-address={old_at+40}',str(a.baseline_rom.parent/'JOUST78.elf')],text=True))
shutil.copy2(a.baseline_rom.parent/'score_value123-assembly.json',dest/'score_value123-assembly.json')
for name in cases:
    shutil.copy2(n/(name+'_video_check.txt'),dest/(name+'_video_check.txt'))
shutil.copy2(a.synth_build_dir/'maxpool_video_check.txt',dest/'synth_maxpool_video_check.txt')
sources = ('tools/finalize_uart_rx140.py tools/native_uart_rx_avr.S tests/native_uart_rx_avr.c tests/native_uart_rx_invoke_avr.S tools/check_uart_rx_assembly.py tools/check_uart_rx_rom_parity.py docs/reference/uart_rx_reader.c.txt docs/iteration_270_uart_rx_assembly.md tools/joust_audio_codegen.py kernel/soundMixerVsync.s tools/finalize_palette139.py tools/native_palette_avr.S tests/native_palette_avr.c tools/check_palette_assembly.py tools/check_palette_rom_parity.py docs/reference/kernel_palette.c.txt docs/iteration_269_kernel_palette_assembly.md kernel/videoMode13/videoMode13.c kernel/videoMode13/paletteTable.h tools/finalize_wait_vsync138.py tools/native_wait_vsync_avr.S tests/native_wait_vsync_avr.c tools/check_wait_vsync_assembly.py tools/check_wait_vsync_rom_parity.py docs/reference/kernel_wait_vsync.c.txt docs/iteration_268_kernel_wait_vsync_assembly.md kernel/uzeboxVideoEngine.c tools/finalize_net_start137.py tools/native_net_start_avr.S tests/native_net_start_avr.c tools/check_net_start_assembly.py tools/check_net_start_rom_parity.py docs/reference/network_start.c.txt docs/iteration_267_network_start_assembly.md firmware-client/client/un_cancel.h firmware-client/client/un_minimal.h firmware-client/client/un_minimal_avr.S firmware-client/include/un_wire.h joust_chat.h tools/finalize_score_popup136.py tools/native_score_popup_avr.S tests/native_score_popup_avr.c tools/check_score_popup_assembly.py tools/check_score_popup_rom_parity.py docs/reference/score_popup.c.txt docs/iteration_266_score_popup_assembly.md tools/finalize_hud_score_digits135.py tools/native_hud_score_digits_avr.S tests/native_hud_score_digits_avr.c tools/check_hud_score_digits_assembly.py tools/check_hud_score_digits_rom_parity.py docs/reference/hud_score_digits.c.txt docs/iteration_265_hud_score_digits_assembly.md tools/finalize_hud_lives134.py tools/native_hud_lives_avr.S tests/native_hud_lives_avr.c tools/check_hud_lives_assembly.py tools/check_hud_lives_rom_parity.py docs/reference/hud_lives.c.txt docs/iteration_264_hud_lives_assembly.md tools/finalize_tiles133.py tools/native_compact_hud_avr.S src/hud_messages.c src/game.c src/platform_stub.c tools/native_view_birds_avr.S tools/native_view_messages_avr.S tools/native_messages_avr.S tools/native_score_raster_avr.inc tools/check_compact_hud_assembly.py tests/native_compact_hud_avr.c tests/native_compact_hud_reference.c tools/check_compact_hud_rom_parity.py docs/iteration_263_60_ram_tiles.md docs/reference/hud_character_writer.c.txt docs/reference/player_palette.c.txt docs/reference/native_hud_messages.c.txt include/joust7800_native132_ram_layout.h tools/finalize_ram132.py tools/check_trimmed_rom_parity.py tools/check_packed_rom_parity.py tools/check_packed_state_parity.py tools/joust_ram_layout.py tools/check_packed_flags_assembly.py tools/check_packed_code_assembly.py tests/native_packed_flags_avr.c tests/native_packed_code_avr.c include/joust7800_config.h include/joust7800_ram_layout.h include/joust7800_packed_ram_layout.h include/joust7800_native_ram_layout.h include/joust7800_packed_flags.h include/joust7800_ram.h docs/reference/native_title_ram_layout.h.txt docs/iteration_262_native_ram_savings.md default/native/kernel/joust_asm_offsets.h default/native/kernel/joust_network_compat.h tools/native_net_score_requests_avr.S docs/reference/network_score_requests.c.txt tests/native_net_score_requests_avr.c tools/check_net_score_requests_assembly.py docs/iteration_261_network_score_requests_assembly.md tools/finalize_score_requests131.py AGENTS.md HANDOFF.md README.md kernel/uzeboxCore.c tools/native_uart_tx_avr.S docs/reference/uart_tx_adapter.c.txt tests/native_uart_tx_avr.c tools/check_uart_tx_assembly.py joust_frontend.h tools/native_score_lifecycle_avr.S docs/reference/network_score_lifecycle.c.txt tests/native_score_lifecycle_avr.c tools/check_score_lifecycle_assembly.py joust_native.c tools/native_object_control_avr.S tests/native_object_control_avr.c tools/check_object_control_assembly.py tools/native_net_barrier_avr.S docs/reference/network_barrier_gates.c.txt docs/reference/network_workspace.c.txt tests/native_net_barrier_avr.c tools/check_net_barrier_assembly.py tools/check_uzenet_autotls.py docs/iteration_260_uart_tx_assembly.md joust_net.c joust_prediction.h '
           'docs/reference/network_accessors.c.txt tools/native_net_accessors_avr.S tests/native_net_accessors_avr.c tools/check_net_accessors_assembly.py tests/native_net_queries_avr.c tools/check_net_queries_assembly.py joust_net.h docs/reference/network_score_fetch.c.txt docs/reference/network_score_head.c.txt tools/native_net_queries_avr.h tools/native_net_score_fetch_avr.S tools/native_net_score_head_avr.S tools/native_net_score_observe_avr.S tools/native_net_score_value_avr.S '
           'tests/native_net_score_fetch_avr.c tools/check_net_score_fetch_assembly.py tests/native_net_score_head_avr.c tools/check_net_score_head_assembly.py tools/build_native.py '
           'default/Makefile gameinfo.properties tools/stack_probe.py tools/check_native_video.py tests/native_video_headless.c '
           'tools/check_joust_attract.py tools/check_joust_room.py tools/check_audio_runtime.py tools/check_joust_end_reply.py tools/finalize_uart_tx130.py').split()
for rel in sources:
    target = dest/'source'/rel
    target.parent.mkdir(parents=True,exist_ok=True)
    shutil.copy2(ROOT/rel,target)
compiler = subprocess.check_output(['avr-gcc','--version'],text=True).splitlines()[0]
assert '7.3.0' in compiler
assert not any(name.startswith(('RefWrite','RefSend','RefLocalBegin','RefClose','RefBoard','RefBegin','RefEnd','RefStatus','RefSeat','RefReason','RefPlayers','RefSeed','RefStalled','RefName')) for name in addresses)
assert 'RefFetch' not in addresses and 'RefHead' not in addresses and 'RefOpen' not in addresses and 'score_open' not in addresses
assert 'memcpy_P' not in addresses
assert 'score_value' not in addresses and '__muluhisi3' not in addresses and '__umulhisi3' not in addresses
assert old['emulator']['commit']==remote_head

assert flags['cases']==49920 and flags['c_and_assembly_match'] and flags['whole_ram_unchanged_outside_flags']
assert code_test['cases']==503552 and code_test['all_25_slots'] and code_test['ram_canaries'] and code_test['zero_register']
assert parity['rom_sha256']==digest
assert parity['updates']==384 and parity['fixtures']==96 and parity['mismatches']==0
assert parity['canonical_bytes']==1173 and parity['current_ram_bytes']==1037 and parity['baseline_ram_bytes']==1037 and parity['full_physical_game_ram_compared']
assert all(q['stack_guard']==16 and q['untouched_stack']>=16 for q in parity['stack_probes'])
assert no_spi['True']['backend']==no_spi['False']['backend']==2 and no_spi['synth_effects_checked']==19
assert no_spi['True']['status']==3 and no_spi['False']['status']==1
for q in (no_spi['True'],no_spi['False']):assert q['audio_enabled'] and q['fallback_game_started']
from joust_ram_layout import RamLayout
legacy=RamLayout(True,revision=132);compact=RamLayout(True)
assert legacy.size==1149 and compact.size==1037 and compact.flags_offset==1001
assert compact.regions[-1]==(0x27f0,6,1031) and (compact.size+3)%16==0
assert symbols['ram']==1037 and addresses['sprites']==addresses['ram_tiles']+60*32-152
assert wave['cases']==65536 and wave['all_bcd_level_bytes']
assert hud['cases']==404224 and hud['hud_writes']==141312 and hud['message_timer_pending_pairs']==262144
assert hud['player_palette_inputs']==768 and hud['guards'] and hud['zero_register'] and hud['unused_ram_canaries']
assert sha(ROOT/'include/joust7800_native_ram_layout.h')==sha(a.baseline_rom.parent/'source/include/joust7800_native_ram_layout.h')
assert not any(name in addresses for name in ('SetupTitleDisplayList','AnimateTitleScreenFrame'))
assert (ROOT/'docs/reference/native_title_ram_layout.h.txt').read_text().split('*/\n',1)[1]==(ROOT/'include/joust7800_packed_ram_layout.h').read_text()


report = dict(build=140,published=False,rom_sha256=digest,program_bytes=program,flash_free=61440-program,compiler=compiler,
              ram_tiles=60,fixed_sram=2000,stack_available=176,required_stack_reserve=176,extra_stack_headroom=0,game_state_bytes=1037,ram_saved_this_build=0,tiles_added_this_build=0,required_test_guard=16,
              emulator=dict(repository=git('remote','get-url','origin'),commit=git('rev-parse','HEAD'),
                            source=str(emulator),remote_head_checked=remote_head,isolated_test_build=True,binary_sha256=sha(emulator/'cuzebox'),openssl=True,timer1_clock=True,gpio=True),
              baseline139_archive_verified=True,baseline139_sha256=sha(a.baseline_rom),
              attract=attract,paired=paired,audio=audio,no_spi_audio=no_spi,packed_flags_baseline_build133=flags,packed_code_baseline_build133=code_test,native_parity=parity,compact_hud_baseline_build133=hud,compact_wave_baseline_build133=wave,hud_lives_baseline_build134=lives_baseline,hud_lives_baseline_build135=lives,hud_lives_asm_bytes=72,hud_score_digits_baseline_build135=digits,hud_score_asm_bytes=112,hud_score_c_bytes_removed=160,packed_reader_bytes=32,packed_reader_baseline_bytes=32,hud_score_reference_matches_baseline=True,native_unit_layouts_verified=11,native_unit_machine_results_verified=11,score_popup_baseline_build136=popup,score_popup_asm_bytes=106,network_start_baseline_build137=startup,network_start_asm_bytes=168,wait_vsync_baseline_build138=wait,wait_vsync_asm_bytes=30,palette_baseline_build139=palette,palette_asm_bytes=38,palette_color_asm_bytes=26,palette_c_bytes_removed=88,palette_table_bytes=226,palette_table_unchanged=True,palette_tail_preserved=True,wait_vsync_local_stack_bytes=2,wait_vsync_baseline_local_stack_bytes=4,session_reuse_storage_aliased=True,private_kernel_uart_tail_nocommon=True,private_kernel_uart_rx_converted=True,uart_rx=rx,uart_rx_asm_bytes=38,uart_rx_c_bytes_removed=46,uart_rx_foreground_owned_tail=True,uart_rx_single_tail_snapshot=True,uart_rx_short_calls_preserved=True,uart_rx_no_interrupt_masking=True,private_kernel_other_implementations_unchanged=True,private_kernel_engine_source_sha256=sha(ROOT/'kernel/uzeboxVideoEngine.c'),private_kernel_mode_source_sha256=sha(ROOT/'kernel/videoMode13/videoMode13.c'),flash_saved_this_build=8,score_requests_baseline_build131=unit,score_requests_current_build_not_retested=True,score_service_limitation=score_limit,object_control_baseline_build128=control,live_tls_baseline_build128=live,live_tls_current_build_not_retested=True,converter_baseline=converter,converter_instruction_structure_unchanged=True,converter_ram_addresses_relocated=False,
              score_fetch_asm_bytes=154,score_head_asm_bytes=128,hud_cache_bytes_saved=12,message_storage_bytes_saved=74,palette_bytes_saved=22,sound_cursor_bytes_saved=4,room_payload_bytes=1040,timer_widths_unchanged=True,uart_tx_c_adapter_removed=True,uart_tx_asm_bytes=40,uart_tx_two_volatile_head_reads=True,uart_tx_data_stored_before_head=True,uart_tx_no_interrupt_masking_or_local_stack=True,private_kernel_uart_source_sha256=sha(ROOT/'kernel/uzeboxCore.c'),online_leaderboard_ui_enabled=False,borrower_instruction_structure_unchanged=True,borrower_tile_addresses_relocated=False,accessor_symbols={name:symbols[name] for name in ('JoustNet_Status','JoustNet_Seat','JoustNet_Reason','JoustNet_Seed','JoustNet_Players','JoustNet_Name','JoustNet_Stalled')},pump_c_bytes=970,score_requests_asm_bytes=354,score_requests_sequential_gates=True,offline_build_passed=True,
              video_fields=sum(m['fields'] for m in metrics),metrics=metrics,
              worst_prepare=max(m['prepare'] for m in metrics),worst_compositor=max(m['compositor'] for m in metrics),
              peak_stack=max([m['stack'] for m in metrics]+[q['peak_stack'] for q in probes]),
              minimum_untouched_stack=min([m['guard'] for m in metrics]+[q['untouched_stack'] for q in probes]),
              shared_kernel_hashes_unchanged=old['shared_kernel_hashes_unchanged'],shared_firmware_edited=False,
              appended_audio_and_scores_unchanged=True,full_pool_source_pixel_verified=True,hardware_tested=False)
assert not any(path.suffix.lower() in ('.key','.crt','.pem','.p12','.pfx','.zip') for path in dest.rglob('*') if path.is_file())
report['evidence_sha256'] = {str(path.relative_to(dest)):sha(path) for path in sorted(dest.rglob('*')) if path.is_file()}
(n/'iteration270-verification.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','flash_free','video_fields','worst_prepare','worst_compositor','peak_stack','minimum_untouched_stack')},indent=2))
