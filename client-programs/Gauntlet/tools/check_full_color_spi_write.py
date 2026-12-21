"""Exercise the playable 256K build's bulk SPI writes and actual HSYNC IRQs.

Debugger reads inspect the device independently of the AVR read routine.
Transfer counts cover low-byte borrow and the sector buffers used by assets.
"""
import hashlib,json
from emulator_calls import Calls,ROOT

GAME=ROOT/'build/full-color-256k/game'
OUT=ROOT/'build/full-color-256k/spi-write-check'


def main():
    OUT.mkdir(parents=True,exist_ok=True)
    normal=hashlib.sha256((ROOT/'default/GAUNT128.UZE').read_bytes()).hexdigest()
    report=dict(passed=False,cartridge_sha256=hashlib.sha256((GAME/'GAUNT256.UZE').read_bytes()).hexdigest(),
                normal_sha256=normal,cases=[],interrupts=[])
    with Calls(GAME,OUT/'emulator',spiram_pages_mode=4,rom_name='GAUNT256.UZE') as c:
        c.api.commands(['WRITE_MEM IO 95 0','WRITE_MEM IO 129 0'])
        assert c.call('SpiRamInitGetSize')[0]==4
        # Debugger I/O reads are side-effect-free: discard flags inherited
        # from startup, then watch for collisions caused by these calls.
        report['startup_spsr']=c.api.memory('IO',77,1)[0]
        c.api.command('WRITE_MEM IO 77 1')
        assert c.api.memory('IO',77,1)[0]==1
        for bank in range(4):
            for length in (1,2,3,6,9,24,64,128,255,256,257,511,512,1023,1024,2048):
                for source in (0x500,0x5ff):
                    address=bank*65536+317
                    data=bytes(((n*73)^(n>>3)^length^bank)&255 for n in range(length))
                    c.write('SRAM',source,data)
                    c.write('SPIRAM',address-1,bytes([165])*(length+2))
                    _,cycles=c.call('SpiRamWriteFrom',[(24,bank,1),(22,address&65535,2),(20,source,2),(18,length,2)])
                    actual=c.api.memory('SPIRAM',address-1,length+2)
                    assert actual==b'\xa5'+data+b'\xa5',('Bulk write bytes/bounds',bank,length,source)
                    assert not c.api.memory('IO',77,1)[0]&64,'SPI write collision'
                    report['cases'].append(dict(bank=bank,length=length,source=source,cycles=cycles))
        # Sequential addressing must carry across 64K, including 128K.
        for address in (65535,131071,196607):
            data=bytes((n*47+23)&255 for n in range(257))
            c.write('SRAM',0x500,data);c.write('SPIRAM',address-1,bytes([165])*259)
            c.call('SpiRamWriteFrom',[(24,address>>16,1),(22,address&65535,2),(20,0x500,2),(18,len(data),2)])
            assert c.api.memory('SPIRAM',address-1,259)==b'\xa5'+data+b'\xa5',('SPI bank carry',address)
            report['cases'].append(dict(address=address,length=len(data),bank_carry=True))
        timings={v['length']:v['cycles'] for v in report['cases'] if v.get('bank')==0 and v.get('source')==0x500}
        assert timings[2]-timings[1]==17 and timings[257]-timings[256]==17,'Bulk write cadence'
        report['byte_spacing_cycles']=17
        # This loop label is in the native helper, not in a replacement fixture.
        # Break immediately before its data OUT, then cover every instruction
        # phase through another byte while RX/TX may still be active.
        start=c.sym['spiramwf_loop']+8
        code=(GAME/'Gauntlet.bin').read_bytes()
        assert code[start:start+2]==b'\x9e\xbd','Expected OUT SPDR,r25 at the audited write boundary'
        for phase in range(13):
            c.api.commands(['WRITE_MEM IO 95 0','WRITE_MEM IO 129 0'])
            for name,value in {'sync_phase':1,'sync_pulse':250,'first_render_line':36,'render_lines_count':0,
                'SpeechEnabled':0,'link_rx_large':0,'link_rx_head':0,'link_tx_left':0,'s240_enabled':0}.items():c.put(name,value)
            for name in ('pre_vsync_user_callback','post_vsync_user_callback'):c.put(name,0,2)
            data=bytes((n*71+phase)&255 for n in range(32));address=60000
            c.write('SRAM',0x500,data);c.write('SPIRAM',address-1,bytes([165])*34)
            c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
            guard=c.sym['__bss_end']&65535
            c.write('SRAM',guard,bytes([165])*(c.sp+1-guard))
            c.write('SRAM',c.sp+1,(c.sym['SpiRamWriteFrom']//2).to_bytes(2,'big')+(c.gate//2).to_bytes(2,'big'))
            args={24:0,22:address&255,23:address>>8,20:0,21:5,18:32,19:0}
            c.api.commands([f'WRITE_REG R{reg} {value}' for reg,value in args.items()])
            before=c.api.command('READ_REGS');c.api.command('STEP_INTO')
            c.api.command(f'RUN_TO {start//2}');c.api.wait()
            first=c.api.command('READ_REGS')['cycle']
            for _ in range(phase):c.api.command('STEP_INTO')
            paused=c.api.command('READ_REGS')['cycle']
            sreg=c.api.memory('IO',95,1)[0]
            for command in ('WRITE_MEM IO 128 0','WRITE_MEM IO 136 27 7','WRITE_MEM IO 132 26 7',
                            'WRITE_MEM IO 54 7','WRITE_MEM IO 111 2','WRITE_MEM IO 129 9',f'WRITE_MEM IO 95 {sreg|128}'):
                c.api.command(command)
            c.api.command('STEP_INTO')
            c.api.command(f'RUN_TO {c.sym["update_sound"]//2}');c.api.wait()
            assert not c.api.memory('IO',95,1)[0]&128,'Expected actual HSYNC interrupt entry'
            c.api.command('STEP_INTO');c.api.command(f'RUN_TO {c.gate//2}');c.api.wait()
            after=c.api.command('READ_REGS')
            assert after['sp']==c.sp+4 and after['regs'][1]==0,'Interrupted bulk write ABI'
            preserved=(0,*range(2,18),20,21,22,23,24,28,29,30,31)
            assert all(before['regs'][n]==after['regs'][n] for n in preserved),'Interrupted bulk write registers'
            untouched=c.api.memory('SRAM',guard,c.sp+1-guard)
            untouched=next((i for i,v in enumerate(untouched) if v!=165),len(untouched))
            assert untouched>=24,('Interrupted bulk write stack guard',phase,untouched)
            c.minimum_guard=min(c.minimum_guard,untouched)
            assert c.api.memory('SPIRAM',address-1,34)==b'\xa5'+data+b'\xa5',('Interrupted bulk write bytes/bounds',phase)
            assert not c.api.memory('IO',77,1)[0]&64,'Interrupted SPI write collision'
            c.api.commands(['WRITE_MEM IO 95 0','WRITE_MEM IO 129 0','WRITE_MEM IO 54 7'])
            report['interrupts'].append(dict(phase=phase,cycles_after_first_out=paused-first,actual_hsync_interrupt=True))
        report['minimum_stack_guard']=c.minimum_guard
    assert normal==hashlib.sha256((ROOT/'default/GAUNT128.UZE').read_bytes()).hexdigest()
    report['passed']=True
    (OUT/'result.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__':main()
