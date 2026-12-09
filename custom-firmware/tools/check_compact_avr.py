"""Validate the 98-byte adapter and retain it in an unpublished SFA2 test link."""
from pathlib import Path
import argparse, json, re
from check_minimal_avr import ROOT, OUT, COMMON, SFA2_LINK, run, size, sha, simulate

def main():
    p=argparse.ArgumentParser();p.add_argument('--sfa2',type=Path,required=True);a=p.parse_args()
    report={'hardware_tested':False,'gameplay_integrated':False}
    report['requests']=simulate('test_compact_avr',['client/un_uart_avr.c','src/un_wire.c','tests/avr_compact_test.c'])
    report['ring']=simulate('test_compact_ring_avr',['-DUM_TEST_COMPACT','client/un_uart_avr.c','tests/avr_minimal_ring.c'],True)
    flags=COMMON+['-flto','-finline-limit=2','-mcall-prologues','-ffunction-sections','-fdata-sections']
    objects=[]
    for name,source,extra in [('compact-adapter','client/un_uart_avr.c',[]),('compact-transport','client/un_minimal_avr.S',[]),('compact-caller','tests/avr_compact_probe.c',['-Dmain=um_unused_main'])]:
        obj=OUT/(name+'.o');run('avr-gcc',*flags,*extra,'-c',source,'-o',obj);objects.append(obj)
    names=['uzeboxVideoEngineCore','uzeboxCore','uzeboxVideoEngine','audio','bus','compositor','combat','spiram','pff','diskio','main','game','fighter_tables','three']
    game=a.sfa2/'build/audio-fifo';rom=a.sfa2/'default/SFA2.uze';before=sha(rom)
    baseline=OUT/'sfa2-compact-baseline.elf';trial=OUT/'sfa2-fit-compact.elf'
    gameobjs=[game/(n+'.o') for n in names]
    run('avr-gcc',*SFA2_LINK,*gameobjs,'-o',baseline)
    for name,elf in [('baseline',baseline),('current',game/'SFA2-walk.elf')]:
        run('avr-objcopy','-O','binary','-R','.eeprom',elf,OUT/(name+'-compact.bin'))
    assert sha(OUT/'baseline-compact.bin')==sha(OUT/'current-compact.bin')
    run('avr-gcc',*SFA2_LINK,'-Wl,--undefined=um_compact_probe',*gameobjs,*objects,'-o',trial)
    for fmt,ext in [('binary','bin'),('ihex','hex')]:run('avr-objcopy','-O',fmt,'-R','.eeprom',trial,trial.with_suffix('.'+ext))
    symbols=re.sub(r'\.lto_priv\.\d+','',run('avr-nm','-n','-S',trial))
    for original,alias in [('GameStartFight','GameReset'),('audio_events_begin','AudioGameEvents')]:
        m=re.search(r'(?m)^([0-9a-f]+) (?:[0-9a-f]+ )?[Tt] '+original+r'$',symbols)
        if m and not re.search(r'(?m) '+alias+r'$',symbols):symbols+=m[1]+' T '+alias+'\n'
    trial.with_suffix('.sym').write_text(symbols)
    b,t=size(baseline),size(trial)
    assert t['static_sram_bytes']-b['static_sram_bytes']==98
    assert t['flash_bytes']<=61440 and sha(rom)==before
    report.update(baseline=b,compact=t,incremental_flash_bytes=t['flash_bytes']-b['flash_bytes'],incremental_static_sram_bytes=98,application_flash_remaining=61440-t['flash_bytes'],stack_capacity_bytes=4096-t['static_sram_bytes'],published_rom_sha256=before,borrowed_setup_workspace_bytes=25,borrowed_setup_scope='Exclusive existing workspace until pending and length are both zero; not a permanent or combat stack allocation.',scope='All client paths retained with a synthetic caller; game never calls it. Actual UART ISR/setup, game integration, rollback state and input history are excluded.',trial_elf_sha256=sha(trial))
    report['source_sha256']={s:sha(ROOT/s) for s in ['client/un_uart_avr.h','client/un_uart_avr.c','tests/avr_compact_probe.c','tests/avr_compact_test.c','tests/avr_minimal_ring.c']}
    (OUT/'compact-avr-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

if __name__=='__main__':main()
