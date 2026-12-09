"""Measure and test the v4 endpoint/minimal AVR transport. Run in WSL."""
from pathlib import Path
import subprocess,json,hashlib
root=Path(__file__).resolve().parents[1];out=root/'build'
out.mkdir(exist_ok=True)
def run(*args):
    p=subprocess.run(list(map(str,args)),cwd=root,text=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
    print(p.stdout,end='');p.check_returncode();return p.stdout
common=['-std=c99','-Os','-Wall','-Wextra','-Werror','-Iinclude','-Iclient']
for sanitize in (False,True):
    target=out/('sanitize_round' if sanitize else 'test_round')
    flags=['-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie'] if sanitize else []
    run('cc',*common,*flags,'src/un_round.c','tests/test_round.c','-o',target)
    run(target)
for sanitize in (False,True):
    target=out/('sanitize_wide' if sanitize else 'test_wide')
    flags=['-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie'] if sanitize else []
    run('cc',*common,*flags,*['src/un_'+n+'.c' for n in ('relay','client','direct','pace','oob')],
        'tests/relay_crypto.c','tests/test_wide.c','-lcrypto','-o',target)
    run(target)
backend=['src/un_endpoint.c','src/un_services.c','src/un_game.c','src/un_client.c','src/un_direct.c','src/un_relay.c','src/un_pace.c','src/un_oob.c','src/un_scores.c','tests/relay_crypto.c']
for name in ('minimal','endpoint','minimal_protocol','pad','services','dropin','live','burst','stream_helpers'):
    sources=['src/un_wire.c']+(['client/un_minimal.c'] if name not in ('endpoint','services','dropin','live','burst') else [])
    if name not in ('minimal','stream_helpers'):sources+=backend
    if name=='minimal_protocol':sources+=['src/un_session.c']
    if name=='pad':sources+=['client/un_pad.c']
    for sanitize in (False,True):
        target=out/(('sanitize_' if sanitize else 'test_')+name)
        flags=['-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie'] if sanitize else []
        run('cc',*common,*flags,*(['-DUN_MINIMAL_STREAM_EXTENSIONS=1'] if name=='stream_helpers' else []),*sources,'tests/test_'+name+'.c','-lcrypto','-o',target)
        run(target)
run('avr-gcc','-mmcu=atmega644',*common,'client/un_minimal_avr.S',
    '-flto','-ffunction-sections','-fdata-sections','-Wl,--gc-sections','tests/avr_minimal_probe.c','-o',out/'avr_minimal_probe.elf')
size=run('avr-size',out/'avr_minimal_probe.elf');text,data,bss=map(int,size.splitlines()[-1].split()[:3])
symbols=run('avr-nm','-S','--size-sort',out/'avr_minimal_probe.elf')
state=next(int(x.split()[1],16) for x in symbols.splitlines() if x.split()[-1]=='serial')
report=dict(passed=True,host_suites=['round','wide','minimal','endpoint','minimal_protocol','pad','services','dropin','live','burst','stream_helpers'],
    sanitizers=['address','undefined'],
    flash_bytes=text+data,static_sram_bytes=data+bss,transport_state_bytes=state,
    backend='AVR assembly; portable C tested above is the behavioral reference',
    rx_ring_bytes=32,tx_ring_bytes=16,request_scratch_bytes=26,
    scope='v4 transport, PA7 entry/flow, rings and synthetic all-opcode caller; not a game client',
    hardware_tested=False,stack_measured=False,
    baseline_flash_bytes=1570,baseline_static_sram_bytes=128,
    before_assembly_flash_bytes=1480,before_assembly_static_sram_bytes=125,
    flash_saved_bytes=1570-text-data,static_sram_saved_bytes=128-data-bss,
    source_sha256={str(p.relative_to(root)):hashlib.sha256(p.read_bytes()).hexdigest()
        for folder in ('client','include','src') for p in (root/folder).glob('*') if p.is_file()})
(out/'minimal-client-size.json').write_text(json.dumps(report,indent=2)+'\n')
