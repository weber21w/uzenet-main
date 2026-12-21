"""Real-game SPI address bytes, bank carries, OUT timing and HSYNC interruption.

Debugger memory supplies independent read/write byte oracles. The original
command delay, final waits and receive-before-next-transmit order are retained.
"""
import argparse,hashlib,json
from pathlib import Path
from emulator_calls import Calls,ROOT


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--game',type=Path,default=ROOT/'build/full-color-256k/game')
    parser.add_argument('--out',type=Path,default=ROOT/'build/full-color-256k/spi-address-check')
    parser.add_argument('--spacing',type=int,choices=(17,18),default=18)
    parser.add_argument('--command-spacing',type=int,choices=(17,18),default=18)
    parser.add_argument('--bulk-spacing',type=int,choices=(17,18))
    parser.add_argument('--bulk-command-spacing',type=int,choices=(17,18))
    options=parser.parse_args();options.out.mkdir(parents=True,exist_ok=True)
    image=(options.game/'GAUNT256.UZE').read_bytes()
    report=dict(passed=False,cartridge_sha256=hashlib.sha256(image).hexdigest(),cases=[],traces=[],interrupts=[])
    with Calls(options.game,options.out/'emulator',spiram_pages_mode=4,rom_name='GAUNT256.UZE') as c:
        def disable():c.api.commands(['WRITE_MEM IO 95 0','WRITE_MEM IO 129 0'])
        def collision():assert not c.api.memory('IO',77,1)[0]&64,'New SPI write collision'
        def returned(size):
            regs=c.api.command('READ_REGS')['regs'];return bytes(regs[24:24+size])
        def args_at(address):return [(24,address>>16,1),(22,address&65535,2)]
        def manual(name,arguments):
            c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
            guard=c.sym['__bss_end']&65535;c.write('SRAM',guard,b'\xa5'*(c.sp+1-guard))
            c.write('SRAM',c.sp+1,(c.sym[name]//2).to_bytes(2,'big')+(c.gate//2).to_bytes(2,'big'))
            commands=[f'WRITE_REG R{reg+n} {(value>>(n*8))&255}' for reg,value,size in arguments for n in range(size)]
            for n in range(0,len(commands),8):c.api.commands(commands[n:n+8])
            before=c.api.command('READ_REGS');c.api.command('STEP_INTO');return before
        def complete(before):
            c.api.command(f'RUN_TO {c.gate//2}');c.api.wait();after=c.api.command('READ_REGS')
            assert after['sp']==c.sp+4 and after['regs'][1]==0,'Manual call return ABI'
            assert all(before['regs'][n]==after['regs'][n] for n in (0,*range(2,18),28,29)),'Manual call saved registers'
            guard=c.sym['__bss_end']&65535;data=c.api.memory('SRAM',guard,c.sp+1-guard)
            untouched=next((n for n,v in enumerate(data) if v!=165),len(data));assert untouched>=24
            c.minimum_guard=min(c.minimum_guard,untouched);collision();return after
        disable();assert c.call('SpiRamInitGetSize')[0]==4
        report['startup_spsr']=c.api.memory('IO',77,1)[0];c.api.command('WRITE_MEM IO 77 1');collision()
        # Cover each address byte, 64K carries and linked scalar widths.
        for bank in range(4):
            for low in (0x0011,0x11ff,0x317d,0xff80,0xffff):
                address=bank*65536+low
                for size in (1,2):
                    if address+size>=262144:continue
                    data=bytes((bank*53+low+n*71+size)&255 for n in range(size))
                    c.write('SPIRAM',address-1,b'\xa5'*(size+2))
                    name=f'SpiRamWriteU{size*8}';reg=20
                    _,cycles=c.call(name,args_at(address)+[(reg,int.from_bytes(data,'little'),size)])
                    assert c.api.memory('SPIRAM',address-1,size+2)==b'\xa5'+data+b'\xa5',('Scalar write',bank,low,size)
                    c.call(f'SpiRamReadU{size*8}',args_at(address));assert returned(size)==data,('Scalar read',bank,low,size)
                    collision();report['cases'].append(dict(kind='scalar',bank=bank,low=low,size=size,write_cycles=cycles))
                for size in (1,64,257,512):
                    if address+size>=262144:continue
                    data=bytes((n*73+bank*31+low+(n>>4))&255 for n in range(size))
                    c.write('SRAM',0x500,data);c.write('SPIRAM',address-1,b'\xa5'*(size+2))
                    _,write_cycles=c.call('SpiRamWriteFrom',args_at(address)+[(20,0x500,2),(18,size,2)])
                    assert c.api.memory('SPIRAM',address-1,size+2)==b'\xa5'+data+b'\xa5',('Bulk write',bank,low,size)
                    c.write('SRAM',0x4ff,b'\xa5'*(size+2))
                    _,read_cycles=c.call('SpiRamReadInto',args_at(address)+[(20,0x500,2),(18,size,2)])
                    assert c.api.memory('SRAM',0x4ff,size+2)==b'\xa5'+data+b'\xa5',('Bulk read',bank,low,size)
                    collision();report['cases'].append(dict(kind='bulk',bank=bank,low=low,size=size,write_cycles=write_cycles,read_cycles=read_cycles))
        # Sequential start uses the same helper, including a tail JMP caller.
        for bank in range(4):
            address=bank*65536+0x37fd;data=bytes((n*79+bank*13)&255 for n in range(16))
            c.write('SPIRAM',address-1,b'\xa5'*18);c.call('SpiRamSeqWriteStart',args_at(address))
            for value in data:c.call('SpiRamSeqWriteU8',[(24,value,1)])
            c.call('SpiRamSeqWriteEnd');assert c.api.memory('SPIRAM',address-1,18)==b'\xa5'+data+b'\xa5'
            collision()
            report['cases'].append(dict(kind='sequential',bank=bank,size=16))
        # Trace actual AVR instruction starts, not inferred source comments.
        traces={};address=3*65536+0x317d
        for name in ('SpiRamReadU8','SpiRamWriteU8','SpiRamReadU16','SpiRamWriteU16','SpiRamReadInto','SpiRamWriteFrom','SpiRamSeqWriteStart'):
            arguments=args_at(address)
            if name.endswith('Into') or name.endswith('From'):arguments += [(20,0x500,2),(18,32,2)]
            elif name=='SpiRamWriteU8':arguments += [(20,71,1)]
            elif name=='SpiRamWriteU16':arguments += [(20,0x9be5,2)]
            before=manual(name,arguments);outs=[];steps=[]
            for _ in range(180):
                regs=c.api.command('READ_REGS');pc=(regs['pc']&32767)*2
                if pc==c.gate:break
                opcode=int.from_bytes(image[512+pc:514+pc],'little');steps.append(pc)
                if opcode&0xfe0f==0xbc0e:
                    reg=opcode>>4&31;outs.append(dict(pc=pc,cycle=regs['cycle'],value=regs['regs'][reg],step=len(steps)-1))
                    if len(outs)==5:break
                c.api.command('STEP_INTO')
            complete(before)
            assert [o['value'] for o in outs[:4]]==[3 if 'Read' in name else 2,3,0x31,0x7d],('Address OUT bytes',name,outs)
            deltas=[b['cycle']-a['cycle'] for a,b in zip(outs,outs[1:])]
            bulk=name in ('SpiRamReadInto','SpiRamWriteFrom')
            spacing=options.bulk_spacing if bulk and options.bulk_spacing is not None else options.spacing
            command_spacing=options.bulk_command_spacing if bulk and options.bulk_command_spacing is not None else options.command_spacing
            assert deltas[:3]==[command_spacing,spacing,spacing],('Address OUT spacing',name,deltas)
            traces[name]=(outs,steps)
            report['traces'].append(dict(name=name,deltas=deltas,outs=outs))
            if name=='SpiRamSeqWriteStart':c.call('SpiRamSeqWriteEnd')
        # Interrupt at every instruction from bank OUT through low-address OUT.
        for name in ('SpiRamReadInto','SpiRamWriteFrom'):
            outs,steps=traces[name];start=outs[1]['pc'];phases=outs[3]['step']-outs[1]['step']+1
            for phase in range(phases):
                disable()
                for key,value in {'sync_phase':1,'sync_pulse':250,'first_render_line':36,'render_lines_count':0,'SpeechEnabled':0,'link_rx_large':0,'link_rx_head':0,'link_tx_left':0,'s240_enabled':0}.items():c.put(key,value)
                for key in ('pre_vsync_user_callback','post_vsync_user_callback'):c.put(key,0,2)
                data=bytes((n*71+phase)&255 for n in range(32));c.write('SRAM',0x500,data)
                c.write('SPIRAM',address-1,b'\xa5'+(data if name=='SpiRamReadInto' else b'\xa5'*32)+b'\xa5')
                if name=='SpiRamReadInto':c.write('SRAM',0x4ff,b'\xa5'*34)
                before=manual(name,args_at(address)+[(20,0x500,2),(18,32,2)])
                c.api.command(f'RUN_TO {start//2}');c.api.wait()
                for _ in range(phase):c.api.command('STEP_INTO')
                sreg=c.api.memory('IO',95,1)[0]
                for command in ('WRITE_MEM IO 128 0','WRITE_MEM IO 136 27 7','WRITE_MEM IO 132 26 7','WRITE_MEM IO 54 7','WRITE_MEM IO 111 2','WRITE_MEM IO 129 9',f'WRITE_MEM IO 95 {sreg|128}'):c.api.command(command)
                c.api.command('STEP_INTO');c.api.command(f'RUN_TO {c.sym["update_sound"]//2}');c.api.wait()
                assert not c.api.memory('IO',95,1)[0]&128,'Actual HSYNC IRQ expected'
                c.api.command('STEP_INTO');complete(before)
                assert c.api.memory('SPIRAM',address-1,34)==b'\xa5'+data+b'\xa5',('Interrupted SPI bytes',name,phase)
                if name=='SpiRamReadInto':assert c.api.memory('SRAM',0x4ff,34)==b'\xa5'+data+b'\xa5',('Interrupted read',phase)
                report['interrupts'].append(dict(name=name,phase=phase,actual_hsync_interrupt=True))
                disable();c.api.command('WRITE_MEM IO 54 7')
        report['minimum_stack_guard']=c.minimum_guard
    report['passed']=True
    (options.out/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ('cases','traces','interrupts')},indent=2))

if __name__=='__main__':main()
