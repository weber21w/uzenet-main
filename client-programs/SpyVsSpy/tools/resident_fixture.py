"""Relocate unchanged test callbacks beside a disjoint, full 2 KiB source RAM."""
from rom import ROOT,write_if_changed


def prepare(directory):
    directory.mkdir(parents=True,exist_ok=True)
    paths=[]
    for name in ('menu_call_fixture.S','ending_io_fixture.S','mainloop_fixture.S','source_data_fixture.S'):
        original=(ROOT/'tests'/name).read_text();text=original
        if name in ('menu_call_fixture.S','source_data_fixture.S'):
            assert text.count('.set spy_oam,0xd1c')==text.count('.set spy_line_admission,0xe34')==1
            text=text.replace('.set spy_oam,0xd1c','.set spy_oam,0x100').replace('.set spy_line_admission,0xe34','.set spy_line_admission,0xf00')
        if name=='menu_call_fixture.S':
            old='    call spy_state_commit\n    movw r24,r14\n    call spy_ppu_tick_930c\n'
            assert text.count(old)==1
            text=text.replace(old,'    movw r24,r14\n    call spy_ppu_tick_930c\n')
        if name=='source_data_fixture.S':
            assert text.count('.Lrom:\n')==1
            text=text.replace('.Lrom:\n','.global resident_data_rom_ready\nresident_data_rom_ready:\n.Lrom:\n')
        target=directory/name;write_if_changed(target,text);paths.append(str(target.relative_to(ROOT)))
    return paths
