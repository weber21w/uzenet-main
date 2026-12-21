"""Feasibility study only: clipped normal hero reads, not a shipped change."""
import argparse,hashlib,json,struct,subprocess,zlib
from pathlib import Path
from emulator_calls import Calls,ROOT
from check_projectile_cull_units import section


def main():
    parser=argparse.ArgumentParser();parser.add_argument('--boundary',action='store_true');options=parser.parse_args()
    boundary=options.boundary
    stem='hero-art-boundary' if boundary else 'hero-art-clip'
    helper='HeroArtReadBoundary' if boundary else 'HeroArtReadClipped'
    test='hero_art_boundary_study.c' if boundary else 'hero_art_clip_study.c'
    cases=26496 if boundary else 6144
    callsite_bytes=6 if boundary else 2
    callsite_cycles=4 if boundary else 1
    out=ROOT/f'build/128k-{stem}-study';out.mkdir(parents=True,exist_ok=True)
    assembly=''.join(section('video-init.S',n) for n in ('ComposeHeroRow','ComposeHeroRows'))
    assembly+=(ROOT/f'experiments/normal-128k/{stem}.S').read_text()
    (out/'kernel.S').write_text(assembly)
    subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-g','-mcall-prologues','-ffunction-sections','-fdata-sections',
        '-Wl,--gc-sections',*(['-Wl,--relax'] if boundary else []),str(ROOT/'tests'/test),str(ROOT/'tests/reference/pair_composition.S'),
        str(out/'kernel.S'),'-o',str(out/'test.elf')],check=True)
    symbols=subprocess.check_output(['avr-nm','-n',str(out/'test.elf')],text=True)
    (out/'Gauntlet.sym').write_text(symbols)
    subprocess.run(['avr-objcopy','-O','binary','-R','.eeprom',str(out/'test.elf'),str(out/'test.bin')],check=True)
    code=(out/'test.bin').read_bytes();header=bytearray(512);header[:8]=b'UZEBOX\x01\0'
    struct.pack_into('<I',header,8,len(code));struct.pack_into('<I',header,334,zlib.crc32(code))
    (out/'GAUNT128.UZE').write_bytes(header+code)
    size_output=subprocess.check_output(['avr-nm','-S',str(out/'test.elf')],text=True)
    helper_bytes=next(int(line.split()[1],16) for line in size_output.splitlines() if line.split()[-1]==helper)
    measurements=[]
    with Calls(out,out/'unit-emulator',resident_bootloader=False) as c:
        assert Path(c.api.command('GET_ROM_INFO')['path']).resolve()==c.rom.resolve()
        assert c.api.memory('SRAM',c.sym['passed'],1)[0]==1
        assert int.from_bytes(c.api.memory('SRAM',c.sym['failure'],2),'little')==0
        assert int.from_bytes(c.api.memory('SRAM',c.sym['cases'],2),'little')==cases
        scenarios=([dict(relative_top=relative) for relative in (-15,-8,-1,0,1,176,177,184,191)] if boundary else
            [dict(fine_y=fy,slot_band_mask=mask) for fy in (0,1,7) for mask in (0,1,2,3,4,6,7)])
        for scenario in scenarios:
            if boundary:
                relative=scenario['relative_top'];argument=relative&255
                start=max(0,-relative)*8;count=(min(16,192-relative)*8)-start
            else:
                fy=scenario['fine_y'];mask=scenario['slot_band_mask'];argument=fy
                slots=bytes(i if mask&(1<<(i//3)) else 255 for i in range(9))
                c.write('SRAM',c.sym['s240_pair_lut']+144,slots)
                active=[row for row in range(16) if mask&(1<<((row+fy)//8))]
                start=active[0]*8 if active else 0;count=(active[-1]+1)*8-start if active else 0
            address=0x40c0 if boundary else 0x4000
            _,cycles=c.call(helper,[(24,address,2),(22,c.sym['s240_pair_lut'],2),(20,argument,1)])
            stub_cycles=0
            if count:
                _,stub_cycles=c.call('SpiReadSmall1',[(24,address+start,2),(22,c.sym['s240_pair_lut']+start,2),(20,count,1)])
            measurements.append(dict(**scenario,start=start,bytes=count,
                helper_cycles_with_mock=cycles,extra_cycles=cycles-stub_cycles if count else cycles))
    spi={}
    with Calls(ROOT/'default',out/'spi-emulator') as c:
        assert Path(c.api.command('GET_ROM_INFO')['path']).resolve()==c.rom.resolve()
        c.api.commands(['WRITE_MEM IO 95 0','WRITE_MEM IO 129 0','WRITE_MEM IO 76 80','WRITE_MEM IO 77 1'])
        assert c.call('SpiRamInitGetSize')[0]==2
        for count in sorted({128}|{m['bytes'] for m in measurements if m['bytes']}):
            _,cycles=c.call('SpiReadSmall1',[(24,120256&65535,2),(22,c.sym['s240_pair_lut'],2),(20,count,1)])
            assert not c.api.memory('IO',77,1)[0]&64
            spi[count]=cycles
    for m in measurements:
        # Include caller setup relative to the existing immediate byte count.
        m['estimated_cycle_delta']=m['extra_cycles']+(spi[m['bytes']] if m['bytes'] else 0)-spi[128]+callsite_cycles
    report=dict(passed=True,prototype_only=True,variant=stem,cases=cases,helper_flash_bytes=helper_bytes,
        callsite_extra_bytes=callsite_bytes,current_flash_remaining=4,standalone_additional_flash_needed=helper_bytes+callsite_bytes-4,
        cartridge_sha256=hashlib.sha256((ROOT/'default/GAUNT128.UZE').read_bytes()).hexdigest(),
        spi_read_cycles=spi,measurements=measurements,
        scope=('Boundary variant: all207 accepted relative Y positions, fine X, four hurt colors, each drawable column and exhausted slots. ' if boundary else 'Slot variant: every fine X/Y, all three-band masks, four hurt colors, mixed clipped slots. ')+'Native AVR output against full-art arithmetic row reference with complete guards. Cycle delta combines measured helper overhead with real128K SPI reads; excludes full-game layout/call-distance effects and is not a gameplay speed claim.')
    (out/'result.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__':main()
