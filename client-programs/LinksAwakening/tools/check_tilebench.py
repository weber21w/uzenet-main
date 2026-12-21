"""Verify actual AVR scratch tiles and reconstruct diagnostic animations.

These pictures combine AVR-composited tiles with a host-rendered background.
They are deliberately NOT screenshots or evidence of real-time scanout.
"""
import json
import struct
from pathlib import Path
from PIL import Image
from room_pack import read_pack
from export_ladx import rgb_dac

ROOT=Path(__file__).resolve().parents[1]

def check(api,out):
    symbols={v[2]:int(v[0],16)&4095 for line in (out/'tilebench.sym').read_text().splitlines()
             if len(v:=line.split())==3 and v[0].startswith('0080')}
    def read(name,n=1): return api.memory('SRAM',symbols[name],n)
    def write(name,values): api.command(f'WRITE_MEM SRAM {symbols[name]} '+ ' '.join(map(str,values)))
    assert read('bench_ready')==b'\x01'
    assert read('bench_error')==b'\x00',read('bench_error')
    fixture=json.loads((out/'fixture.json').read_text())
    asset=(out/'BENCH.DAT').read_bytes()
    assert api.memory('SPIRAM',0,len(asset))==asset
    guard_start=symbols['__bss_end']
    guard_end=min(4096,api.command('READ_REGS')['sp']-64)
    assert guard_end>guard_start
    for a in range(guard_start,guard_end,64):
        api.command(f'WRITE_MEM SRAM {a} '+ ' '.join(['165']*min(64,guard_end-a)))
    records=[]; pictures=[]; verified=0
    for room,name in enumerate(fixture['rooms']):
        pack=read_pack((ROOT/'default/rooms/packs'/f'{name}.RPK').read_bytes())
        parts=pack['parts']; palette=parts['palettes_dac']; background=[]; priority=[]
        for y in range(128):
            for x in range(160):
                cell=y//8*20+x//8
                b=parts['background'][pack['refs'][cell]+(y%8)*2+(x%8)//4]
                color=(b>>(6-2*(x%4)))&3
                background.append(palette[(parts['attributes'][cell]&7)*4+color])
                priority.append(bool(color and parts['attributes'][cell]&128))
        frames=[]
        for frame in range(56):
            overlap=frame>=48
            write('bench_overlap',[int(overlap)])
            if frame==48:
                # Exercise BG priority even when a chosen room has none set.
                write('attributes',[a|128 for a in parts['attributes']])
                for y in range(128):
                    for x in range(160):
                        cell=y//8*20+x//8
                        b=parts['background'][pack['refs'][cell]+(y%8)*2+(x%8)//4]
                        priority[y*160+x]=bool((b>>(6-2*(x%4)))&3)
            write('bench_room',[room]);write('bench_frame',[frame,0]);write('bench_request',[1])
            for _ in range(10):
                api.frames(2)
                if read('bench_request')==b'\x00':break
            assert read('bench_error')==b'\x00',(read('bench_error'),read('bench_ticks',2),read('bench_count'),read('bench_fetch_ticks',2),read('bench_expand_ticks',2))
            assert read('bench_request')==b'\x00','Request incomplete'
            count=read('bench_count')[0]
            positions=list(zip(*[iter(read('bench_positions',12))]*2))
            expected=background.copy()
            for sx,sy in positions:
                for py in range(16):
                    for px in range(16):
                        color=fixture['sprite'][py*16+px];index=(sy+py)*160+sx+px
                        if color and not priority[index]:expected[index]=fixture['palette'][color]
            cells=struct.unpack('<'+'H'*count,read('bench_cells',count*2))
            tiles=read('bench_tiles',count*32)
            actual=background.copy()
            assert len(set(cells))==count and count<=56
            touched={ty*20+tx for sx,sy in positions
                     for ty in range(sy//8,(sy+15)//8+1)
                     for tx in range(sx//8,(sx+15)//8+1)}
            assert set(cells)==touched,'Overlapping sprites did not share destination cache entries'
            if not overlap: assert count>=40
            for slot,cell in enumerate(cells):
                for y in range(8):
                    for x in range(8):
                        b=tiles[slot*32+y*4+x//2];color=(b>>(0 if x&1 else 4))&15
                        if color&8: color&=3
                        dac=fixture['palette'][color-4] if color>=4 else palette[(parts['attributes'][cell]&7)*4+color]
                        actual[(cell//20*8+y)*160+cell%20*8+x]=dac
            mismatches=sum(a!=b for a,b in zip(actual,expected))
            assert not mismatches,(name,frame,mismatches)
            verified+=20480
            ticks=int.from_bytes(read('bench_ticks',4),'little')
            fetch=int.from_bytes(read('bench_fetch_ticks',2),'little')
            expand=int.from_bytes(read('bench_expand_ticks',2),'little')
            records.append(dict(room=name,frame=frame,overlap=overlap,tiles=count,cycles=ticks,fetch_cycles=fetch,expand_cycles=expand))
            image=Image.new('RGB',(160,128));image.putdata([rgb_dac(c) for c in actual])
            if not overlap: frames.append(image.resize((480,384),Image.Resampling.NEAREST))
        path=out/f'{name}.gif'
        frames[0].save(path,save_all=True,append_images=frames[1:],duration=33,loop=0)
        frames[7].save(out/f'{name}.png');pictures.append(str(path))
        print(name, 'max cycles',max(r['cycles'] for r in records if r['room']==name),flush=True)
    guard=api.memory('SRAM',guard_start,guard_end-guard_start)
    untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard))
    assert untouched>=64,('Stack guard',untouched)
    maximum=max(records,key=lambda r:r['cycles'])
    result=dict(passed=True,frames=len(records),pixels_verified=verified,peak_tiles=max(r['tiles'] for r in records),
        minimum_stress_tiles=min(r['tiles'] for r in records if not r['overlap']),maximum=maximum,
        gross_blank_cycles_128_lines=476840-128*1820,
        gross_blank_cycles_144_lines=476840-144*1820,
        stack_guard_untouched_bytes=untouched,stack_guard_checked_bytes=len(guard),
        pictures=pictures,records=records,
        limitation='Video interrupts suspended during timed work. Captures reconstruct AVR scratch tiles over host background. Excludes live SPI background scanout, IRQ/audio, game logic and background animation. One sprite palette; 56 allocated scratch tiles. Includes overlap and forced BG-priority cases. Does not establish 60 FPS.')
    (out/'results.json').write_text(json.dumps(result,indent=2)+'\n')
    return {k:v for k,v in result.items() if k!='records'}
