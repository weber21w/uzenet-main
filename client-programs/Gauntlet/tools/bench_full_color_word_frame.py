"""192-line native color-stream burst with the real kernel mixer/HSYNC.

No game loop/VSYNC yet. Checks per-line periods, HUD handoff, circular rows,
and exact first-pixel positions. Keeps the normal cartridge unchanged.
"""
import argparse,hashlib,json,re,struct,subprocess,zlib
from emulator_calls import Calls,ROOT,OUT as FIRMWARE

OUT=ROOT/'build/full-color-256k/word-frame-probe'


def main():
    parser=argparse.ArgumentParser();parser.add_argument('--tail',type=int);parser.add_argument('--fine',type=int);options=parser.parse_args()
    scroll=options.fine is not None
    if scroll:assert options.fine in range(8)
    if options.tail is None:options.tail=4 if scroll else 46
    OUT.mkdir(parents=True,exist_ok=True)
    original=(FIRMWARE/'GAUNT128.UZE').read_bytes();symbols=(FIRMWARE/'Gauntlet.sym').read_text()
    sym={v[2]:int(v[0],16) for line in symbols.splitlines() if len(v:=line.split())==3}
    imports={a:sym[b] for a,b in {'fc_word_address':'s240_address','fc_word_row':'s240_stride_lo',
        'fc_word_fine':'s240_fine','fc_hsync_pulse':'hsync_pulse','fc_word_hsync_spi':'s240_hsync_spi'}.items()}
    def avr(*args):return subprocess.check_output(['wsl','--exec',*args],cwd=ROOT,text=True)
    stem=OUT.relative_to(ROOT).as_posix()+'/'
    avr('avr-gcc','-mmcu=atmega644','-nostdlib','-nostartfiles','-Wl,-Ttext=0xa000','-Wl,-e,FullColorWordFrame',
        '-Wa,-L','-DFC_WORD_HSYNC=1',f'-DFC_WORD_SCROLL={int(scroll)}',f'-DFC_WORD_TAIL_PAD={options.tail}','-Iexperiments/full-color',
        *(f'-Wl,--defsym,{key}={value}' for key,value in imports.items()),
        'experiments/full-color/word-stream-line.S','experiments/full-color/word-frame.S',
        'experiments/full-color/hud-line.S','-o',stem+'probe.elf')
    avr('avr-objcopy','-O','binary',stem+'probe.elf',stem+'probe.bin');linked=avr('avr-nm',stem+'probe.elf')
    ps={v[2]:int(v[0],16) for line in linked.splitlines() if len(v:=line.split())==3};code=(OUT/'probe.bin').read_bytes()
    if scroll:
        ports=[(int(pc,16),int(reg)) for pc,reg in re.findall(r'^\s*([0-9a-f]+):.*\bout\s+0x08,\s*r(\d+)',
            avr('avr-objdump','-d',stem+'probe.elf'),re.M)]
        head=ps[f'.Lword_head{options.fine}'];head_end=ps[f'.Lword_head{options.fine+1}'] if options.fine<7 else ps['.Lword_tail1']
        first_pc,first_reg=next((p,r) for p,r in ports if head<=p<head_end)
    else:first_pc,first_reg=ps['fc_word_pixel0'],2
    rom=bytearray(original);rom[512+0xa000:512+0xa000+len(code)]=code
    size=struct.unpack_from('<I',rom,8)[0];struct.pack_into('<I',rom,334,zlib.crc32(rom[512:512+size]))
    (OUT/'GAUNT128.UZE').write_bytes(rom);(OUT/'Gauntlet.sym').write_text(symbols+'\n'+linked)
    with Calls(OUT,OUT/'emulator',spiram_pages_mode=4) as c:
        assert c.call('SpiRamInitGetSize')[0]==4
        pages=(1,2,3,4,6,7,8,9,10,11,12,13)
        tables={page:bytes((page*23+i*7)&255 for i in range(256)) for page in pages}
        for page,table in tables.items():c.write('SRAM',page*256,table)
        field=bytearray()
        for row in range(200):
            for col in range(63):
                a=pages[(row+col)%12];b=pages[(row*3+col)%12]
                field.extend((a<<4|b,(row*17+col*13)%253,(row*29+col*11)%253))
        c.write('SPIRAM',16384,field);c.write('SRAM',0x501,bytes((i*71+19)&255 for i in range(240)))
        c.put('s240_enabled',0);c.put('SpeechEnabled',0);c.put('link_rx_large',0);c.put('link_rx_head',0);c.put('link_tx_left',0)
        c.put('sync_pulse',200)
        c.put('s240_fine',options.fine or 0)
        start_row=83;start_col=31;address=16384+start_row*189+start_col*3
        c.write('SRAM',sym['s240_address'],address.to_bytes(3,'big'));c.put('s240_stride_lo',start_row)
        c.api.command('WRITE_MEM IO 95 0');c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
        c.write('SRAM',c.sp+1,(ps['FullColorWordFrame']//2).to_bytes(2,'big')+(c.gate//2).to_bytes(2,'big'))
        before=c.api.command('READ_REGS');c.api.command('STEP_INTO')
        hud_times=[]
        hud_first_pixel=None
        for row in range(8):
            c.api.command(f'RUN_TO {sym["hsync_pulse"]//2}');c.api.wait();state=c.api.command('READ_REGS');hud_times.append(state['cycle'])
            if row==0:
                c.api.command(f'RUN_TO {ps["fc_hud_pixels"]//2}');c.api.wait();state=c.api.command('READ_REGS')
                hud_first_pixel=state['cycle']+48-hud_times[-1]
            c.api.command('STEP_INTO')
        times=[];pixels=[]
        for row in range(184):
            c.api.command(f'RUN_TO {sym["s240_hsync_spi"]//2}');c.api.wait();state=c.api.command('READ_REGS');times.append(state['cycle']+3)
            expected_address=16384+((start_row+row)%200)*189+start_col*3
            got=(state['regs'][12]<<16)|(state['regs'][7]<<8)|state['regs'][6]
            assert got==expected_address,(row,'row address',got,expected_address)
            if row in (0,116,117,183):
                c.api.command(f'RUN_TO {first_pc//2}');c.api.wait();state=c.api.command('READ_REGS')
                a,left,right=field[(expected_address-16384):(expected_address-16384)+3]
                colors=tables[a>>4][left:left+4]+tables[a&15][right:right+4]
                assert state['regs'][first_reg]==colors[options.fine or 0]
                pixels.append(dict(row=row,offset=state['cycle']-times[-1]))
            c.api.command('STEP_INTO')
        c.api.command(f'RUN_TO {sym["hsync_pulse"]//2}');c.api.wait()
        final_hsync=c.api.command('READ_REGS')['cycle']
        c.api.command(f'RUN_TO {c.gate//2}');c.api.wait();after=c.api.command('READ_REGS')
        assert after['sp']==c.sp+4 and after['regs'][1]==0
        assert all(before['regs'][r]==after['regs'][r] for r in (*range(2,18),28,29))
        periods=[b-a for a,b in zip(times,times[1:])];handoff=times[0]-hud_times[-1]
        assert all(value==1820 for value in periods)
        assert handoff==1820 and final_hsync-times[-1]==1820
        assert all(pixel['offset']==hud_first_pixel for pixel in pixels)
        result=dict(tail=options.tail,fine=options.fine,code_bytes=len(code),hud_periods=sorted({b-a for a,b in zip(hud_times,hud_times[1:])}),
            world_periods=sorted(set(periods)),handoff_cycles=handoff,final_hsync_period=final_hsync-times[-1],
            hud_first_pixel_offset=hud_first_pixel,first_pixels=pixels,
            total_cycles=after['cycle']-before['cycle'],expected_frame_cycles=192*1820,
            full_color_word_lines=184,scope='Native burst timing with mixer; not VSYNC/gameplay integration')
        (OUT/(f'result-fine{options.fine}.json' if scroll else 'result.json')).write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
    assert (FIRMWARE/'GAUNT128.UZE').read_bytes()==original


if __name__=='__main__':main()
