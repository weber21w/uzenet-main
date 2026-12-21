"""Install the validated burst ROM locally. Does not publish to UzeNet."""
from pathlib import Path
import hashlib,json,os,shutil
R=Path(__file__).resolve().parents[1]
C=Path(os.environ.get('SFA2_ROLLBACK_OUT',R/'build/rollback-burst'))
P=Path(os.environ.get('SFA2_ROLLBACK_RELEASE',R/'build/rollback-burst-release'))
build=int(os.environ.get('SFA2_RELEASE_BUILD','5'))
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
memory=json.loads((C/'memory.json').read_text())
code_sha=memory['code_sha256']
assert memory['flash_bytes']<=61440 and memory['static_sram_bytes']<4096
assert sha(C/'SFA2-walk.bin')==sha(R/'build/audio-fifo/SFA2-walk.bin')==code_sha
reports={}
game_check='network-worst-case-checks.json' if memory.get('network_assembly') else 'network-game-checks.json'
paths=[C/game_check,C/'network-session-checks.json',
             C/'network-worst-case-checks.json',C/'network-scanout-checks.json',
             C/'input-bits-checks.json',P/'scanout-pixel-checks.json',
             P/'title-handoff-checks.json',P/'verification.json']
if memory.get('network_assembly'):paths.append(C/'network-core-checks.json')
if memory.get('network_poll_assembly'):paths.append(C/'network-poll-checks.json')
if memory.get('bus_assembly'):paths.extend([C/'bus-assembly-checks.json',P/'bus-performance-checks.json'])
if (P/'voice-assignment-checks.json').exists():paths.append(P/'voice-assignment-checks.json')
if (P/'voice-event-avr-checks.json').exists():paths.append(P/'voice-event-avr-checks.json')
for name in ('gen-cue-avr-checks.json','gen-cue-replay-checks.json','presentation-cue-avr-checks.json','presentation-timeline-checks.json','production-control-avr-checks.json','cpu-control-equivalence-checks.json'):
    if (P/name).exists():paths.append(P/name)
for path in paths:
    d=json.loads(path.read_text());assert d['passed'],path
    observed=d.get('code_sha256',d.get('flash_sha256'))
    if observed:assert observed==code_sha,(path,observed)
    reports[path.name]=sha(path)
minimum_gap=4096
for name in [game_check,'network-session-checks.json','network-worst-case-checks.json']:
    d=json.loads((C/name).read_text())
    assert d['lost_burst_recovered'] and d['lost_burst_ack_recovered']
    assert min(s['gap_bytes'] for s in d['stack'])>=32
    minimum_gap=min(minimum_gap,*(s['gap_bytes'] for s in d['stack']))
if (P/'gen-cue-avr-checks.json').exists():
    gap=json.loads((P/'gen-cue-avr-checks.json').read_text())['minimum_tested_stack_gap']
    assert gap>=32
    minimum_gap=min(minimum_gap,gap)
if (P/'gen-cue-replay-checks.json').exists():
    assert json.loads((P/'gen-cue-replay-checks.json').read_text())['game_source_sha256']==sha(R/'fifo_display/game.c')
if (P/'presentation-cue-avr-checks.json').exists():
    check=json.loads((P/'presentation-cue-avr-checks.json').read_text())
    assert check['minimum_tested_stack_gap']>=32
    minimum_gap=min(minimum_gap,check['minimum_tested_stack_gap'])
if (P/'presentation-timeline-checks.json').exists():
    check=json.loads((P/'presentation-timeline-checks.json').read_text())
    assert check['presentation_header_sha256']==sha(R/'fifo_display/presentation.h')
    assert check['voice_cue_source_sha256']==sha(R/'assets/presentation-voices.json')
if (P/'production-control-avr-checks.json').exists():
    check=json.loads((P/'production-control-avr-checks.json').read_text())
    assert check['minimum_tested_stack_gap']>=32
    minimum_gap=min(minimum_gap,check['minimum_tested_stack_gap'])
if (P/'cpu-control-equivalence-checks.json').exists():
    assert json.loads((P/'cpu-control-equivalence-checks.json').read_text())['source_sha256']==sha(R/'fifo_display/game.c')
assert max(json.loads((C/'network-worst-case-checks.json').read_text())['largest_burst'])==4
verification=json.loads((P/'verification.json').read_text())
if (P/'voice-assignment-checks.json').exists():
    assert json.loads((P/'voice-assignment-checks.json').read_text())['data_sha256']==verification['data_sha256']
if (P/'voice-event-avr-checks.json').exists():
    assert json.loads((P/'voice-event-avr-checks.json').read_text())['rom_sha256']==verification['sha256']
if (P/'gen-cue-avr-checks.json').exists():
    assert json.loads((P/'gen-cue-avr-checks.json').read_text())['rom_sha256']==verification['sha256']
for name in ('presentation-cue-avr-checks.json','presentation-timeline-checks.json','production-control-avr-checks.json'):
    if (P/name).exists():assert json.loads((P/name).read_text())['rom_sha256']==verification['sha256']
assert sha(P/'SFA2.uze')==verification['sha256']==sha(R/'build/audio-fifo/SFA2.uze')
if memory.get('bus_assembly'):
    assert json.loads((P/'bus-performance-checks.json').read_text())['rom_sha256']==verification['sha256']
for dest in [R/'default/SFA2.uze',Path('C:/uzenet-master/client-programs/SFA2.uze')]:
    temporary=dest.with_suffix('.uze.new')
    shutil.copyfile(P/'SFA2.uze',temporary)
    os.replace(temporary,dest)
    assert sha(dest)==verification['sha256']
result=dict(passed=True,build=build,published=False,local_default_updated=True,
    network_assembly=memory.get('network_assembly',False),
    network_poll_assembly=memory.get('network_poll_assembly',False),
    bus_assembly=memory.get('bus_assembly',False),
    rom_sha256=verification['sha256'],code_sha256=code_sha,
    flash_bytes=memory['flash_bytes'],static_sram_bytes=memory['static_sram_bytes'],
    uart_bytes=98,rx_ring_bytes=32,snapshot_bytes=memory['snapshot_bytes'],snapshot_spi_bytes=4096,
    rollback_window=4,minimum_tested_stack_gap=minimum_gap,physical_hardware_tested=False,
    requires='UART v4 BURST 36 / BURST_ACK 37 and DISPLAY_NAME 30',reports=reports)
(P/'local-install.json').write_text(json.dumps(result,indent=2)+'\n')
(R/'default/build.json').write_text(json.dumps(dict(build=build,published=False,
    rom_sha256=result['rom_sha256'],memory=json.loads((R/'build/audio-fifo/memory.json').read_text()),
    validation='Bundled rollback: paired AVR combat, quit, four-tick repair, lost burst/ACK, CRC/desync, audio/stack, pixel and title checks passed. Physical hardware untested.'),indent=2)+'\n')
print(json.dumps(result,indent=2))
