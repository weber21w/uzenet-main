#!/usr/bin/env python3
"""Verify bounded active SPI reception beside repeat-packet pixels and mixing.

The debugger installs published display rows before HSYNC. A real pending SPI
READ fills a separate bounded buffer during pixels; received rows do not feed
the raster yet. This does not qualify complete field streaming or gameplay.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import random
import subprocess
from build_repeat_rx_video import build
from check_fat import write_memory
from check_sparse import palette_lut
from check_sparse_pixel_kernel import expected
from emulator import Emulator
from generate_sparse_scanline import WIDTHS
from repeat_format import expand
from repeat_frame_format import rows as field_rows
from rom import ROOT,write_if_changed


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


def pixel_cases():
    result=[];pal=bytes([0xe4])*4
    masks=[0,3,0xc0000000,0x55555555,0xaaaaaaaa,0xffff,0xffff0000,0xff00ff00,0x00ffff00]+[1<<n for n in range(32)]
    for mask in masks:
        packet=mask.to_bytes(4,'little')+bytes((i*73+17)&255 for i in range(64+2*mask.bit_count()))
        result.append((f'legacy-{mask:08x}',packet,pal))
    # Every repeat bit, long runs and alternating dispatch, including byte edges.
    for repeat in [1<<n for n in range(1,32)]+[0xfffffffe,0xaaaaaaaa,0x55555554,0xff00ff00,0x00ffff00]:
        for mask in (0,0xffff):
            data=bytearray()
            for cell in range(32):
                if repeat>>cell&1:continue
                previous=bytes((cell*7+i*3)&15 for i in range(4))
                data.extend(previous if mask>>cell&1 else bytes([previous[0]|previous[1]<<4,previous[2]|previous[3]<<4]))
            packet=b'\xff'*4+mask.to_bytes(4,'little')+repeat.to_bytes(4,'little')+data
            if len(packet)<=100:result.append((f'repeat-{repeat:08x}-{mask:08x}',packet,bytes(4)))
    for upper in (False,True):
        mask=0xffff0000 if upper else 0xffff
        chunks=[bytes([0x31,0xa5]),bytes([0x10,0x72,0xac,0xfe])]
        data=b''.join(chunks[bool(mask>>c&1)] for c in (0,16))
        result.append((f'repeat-colored-{int(upper)}',b'\xff'*4+mask.to_bytes(4,'little')+bytes.fromhex('fefffeff')+data,bytes(4)))
    return result


def trace(emu):
    status=emu.command('MEM_TRACE STATUS');assert status['first_seq']==0 and status['count']<status['capacity']
    events=[];seq=0
    while len(events)<status['count']:
        page=emu.command(f'MEM_TRACE READ {seq} 128');assert page['events'];events+=page['events'];seq=page['next_seq']
    return events


def session(args,elf,path):
    path.mkdir(exist_ok=True,parents=True)
    dump=path/'coderom.bin'
    if not dump.exists():dump.symlink_to('/dev/null')
    return Emulator(args.emulator,elf.with_suffix('.uze'),path)


def main(args):
    directory,elf,symbols,dependencies=build(args)
    if args.build_only:return
    a=lambda n:symbols[n]&65535
    archives=sorted((ROOT/'data/tests/sparse-repeat-frame/fields').glob('*.bin'));assert len(archives)==23
    paths=('tools/check_repeat_rx_video.py','tools/build_repeat_rx_video.py','tools/generate_repeat_rx_scanline.py','tools/generate_repeat_scanline.py',
           'tools/generate_packed_scanline.py','tools/generate_sparse_scanline.py','tools/repeat_format.py','tools/repeat_frame_format.py',
           'tools/check_sparse.py','tools/check_sparse_pixel_kernel.py','tools/emulator.py','tools/check_fat.py','tools/sparse_format.py',
           'tools/nes_colors.py','tools/title_assets.py','data/sparse/pair-vertices.bin','data/sparse/palette-indices.bin',
           'data/stream/nes-dac.bin',
           *(str(p.relative_to(ROOT)) for p in archives))
    hashes={p:h(ROOT/p) for p in paths};deps={str(p):h(p) for p in dependencies}
    source=bytes((i*73+19)&255 for i in range(2048));colors=bytes((i*17)&63 for i in range(32));mask=30
    base_cases=pixel_cases()
    test_cases=[(name+f'-capacity-{n}',packet,pal,n) for name,packet,pal in base_cases for n in (0,1,2,128)]
    full=next(c for c in base_cases if c[0]=='repeat-fffffffe-00000000')
    test_cases += [(full[0]+f'-all-capacity-{n}',full[1],full[2],n) for n in range(129)]
    if args.quick:test_cases=test_cases[:2]+[c for c in test_cases if c[0].startswith(full[0]+'-all-capacity-') and c[3] in (0,1,2,3,61,62,63,128)]
    external=bytes((i*73+(i>>3)*17+0x51)&255 for i in range(0x20000))
    stream_start=0x1fff8
    def stream(cursor,count):return bytes(external[(stream_start+cursor+i)&0x1ffff] for i in range(count))
    def receives(packet,limit):
        repeat=int.from_bytes(packet[8:12],'little') if packet[:4]==b'\xff'*4 else 0
        clocks=[29+46*c+t for c in range(31) if repeat>>(c+1)&1 for t in (14,32)]
        return clocks[:limit]

    profiles=[];results=[];beam_pixels=0
    binary=directory/'program.bin';subprocess.run([args.avr_prefix+'objcopy','-O','binary','-j','.text',str(elf),str(binary)],check=True)
    program=binary.read_bytes();words=len(program)//2
    def stop(emu,name):
        emu.command(f'RUN_TO {symbols[name]//2}');emu.wait();assert emu.command('READ_REGS')['pc']&0x7fff==symbols[name]//2
    def palette(emu,colors,mask):
        cache=bytearray(96);cache[60:92]=colors;cache[93]=mask
        stop(emu,'field_video_run');write_memory(emu,'SRAM',a('field_video_cache'),cache)
        write_memory(emu,'SRAM',a('field_video_kind'),b'\1');stop(emu,'field_video_done')
        assert emu.memory('SRAM',a('field_video_status'),1)==bytes([bool(mask&224)])
        if not mask&224:assert emu.memory('SRAM',0x900,1025)==palette_lut(colors,mask)
    def arm(emu):
        write_memory(emu,'SPIRAM',0,external)
        write_memory(emu,'SRAM',a('field_video_rx_count'),bytes([0,1,0xf8,0xff]))
        blank=bytes(68);write_memory(emu,'SRAM',a('spy_pair_row0'),blank+bytes(128-68))
        write_memory(emu,'SRAM',a('spy_pair_row1'),blank+bytes(128-68))
        write_memory(emu,'SRAM',a('spy_pair_palpacked'),bytes(4))
        stop(emu,'field_video_run');write_memory(emu,'SRAM',a('field_video_kind'),b'\0');stop(emu,'field_video_armed')
    def install(emu,packet,pal):
        regs=emu.command('READ_REGS')['regs'];pointer=regs[24]|regs[25]<<8
        data=packet+bytes([0xa7])*(128-len(packet));write_memory(emu,'SRAM',pointer,data)
        pages=bytes(9+((pal[i//4]>>(i%4*2))&3) for i in range(16))
        write_memory(emu,'SRAM',a('spy_packed_palrow'),pages)
        return pointer,data
    def receive_target(emu,limit):
        pointer=a('spy_repeat_rx_buffer');write_memory(emu,'SRAM',pointer,bytes([0xa7])*128)
        emu.commands([f'WRITE_REG R21 {limit}',f'WRITE_REG R30 {pointer&255}',f'WRITE_REG R31 {pointer>>8}'])
        return pointer
    with session(args,elf,directory/'profiles') as emu:
        stop(emu,'field_video_ready');write_memory(emu,'SRAM',0x100,source);palette(emu,colors,mask)
        rng=random.Random(0x52505433);references=[]
        for number in range(len(test_cases)):
            seed=bytearray(rng.randrange(256) for _ in range(24));seed[19]&=127;seed[20]=number%2
            seed[21]=(0,1,2,255)[number%4];seed[16]=(0,1,255)[number%3]
            stop(emu,'field_video_run');write_memory(emu,'SRAM',a('field_video_kind'),b'\2')
            write_memory(emu,'SRAM',a('spy_packed_audio'),seed);stop(emu,'field_video_done')
            references.append((bytes(seed),emu.memory('SRAM',a('spy_packed_audio'),24)))
        for invalid in (129,255):
            stop(emu,'field_video_run');write_memory(emu,'SRAM',a('field_video_kind'),b'\0')
            write_memory(emu,'SRAM',a('field_video_rx_count'),bytes([invalid]))
            guard=bytes([0xa7])*128;write_memory(emu,'SRAM',a('spy_repeat_rx_buffer'),guard)
            stop(emu,'field_video_done')
            assert emu.memory('SRAM',a('field_video_status'),1)==b'\2' and emu.memory('SRAM',a('spy_repeat_rx_buffer'),128)==guard
        arm(emu);emu.command('VIDEO_BEAM ENABLE');cursor=0
        for number,((name,packet,pal,limit),(seed,reference)) in enumerate(zip(test_cases,references)):
            stop(emu,'spy_packed_hsync');pointer,data=install(emu,packet,pal)
            write_memory(emu,'SRAM',a('spy_packed_audio'),seed)
            target_pointer=receive_target(emu,limit)
            emu.commands(f'WRITE_REG R{r} {(r*37+number*17)&255}' for r in (22,23))
            measured={};pixels=expected(expand(packet),pal,colors,mask)
            for entry,duration in (('spy_packed_hsync',159),('spy_packed_prefix',75),('spy_packed_draw_line',1506)):
                if entry!='spy_packed_hsync':stop(emu,entry)
                before=emu.command('READ_REGS');emu.commands(['PROFILE CLEAR','PROFILE ON','MEM_TRACE CLEAR','MEM_TRACE ENABLE'])
                emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS');emu.commands(['PROFILE OFF','MEM_TRACE DISABLE'])
                elapsed=after['cycle']-before['cycle'];assert elapsed==duration,(name,entry,elapsed)
                for r in (1,2,3,22,23):assert before['regs'][r]==after['regs'][r],(name,entry,r)
                events=trace(emu)
                spi_reads=[e['abs_cycle']-before['cycle'] for e in events if e['region']=='IO' and e['mode']=='R' and e['addr']==0x4e]
                spi_writes=[e['abs_cycle']-before['cycle'] for e in events if e['region']=='IO' and e['mode']=='W' and e['addr']==0x4e]
                rx_clocks=receives(packet,limit) if entry=='spy_packed_draw_line' else []
                assert spi_reads==rx_clocks,(name,'Receive clocks',spi_reads,rx_clocks)
                # IN is traced before its clock; OUT is traced after it.
                assert spi_writes==[c+2 for c in rx_clocks],(name,'SPI write clocks',spi_writes,rx_clocks)
                assert all(b-a>=18 for a,b in zip(spi_reads,spi_reads[1:]))

                row=dict(cycles=elapsed)
                if entry=='spy_packed_hsync':
                    assert emu.memory('SRAM',a('spy_packed_audio'),24)==reference
                    sync=[(e['abs_cycle']-before['cycle'],e['value']&1) for e in events if e['region']=='IO' and e['mode']=='W' and e['addr']==0x25]
                    pwm=[(e['abs_cycle']-before['cycle'],e['value']) for e in events if e['region']=='IO' and e['mode']=='W' and e['addr']==0xb3]
                    assert sync==[(2,0),(144,1)] and pwm==[(16,seed[23])]
                elif entry=='spy_packed_prefix':
                    flags=packet[4:8] if packet[:4]==b'\xff'*4 else packet[:4]
                    repeats=packet[8:12] if packet[:4]==b'\xff'*4 else bytes(4)
                    assert bytes(after['regs'][4:8])==flags and bytes(after['regs'][16:20])==repeats
                else:
                    for r in (*range(4,8),*range(16,20)):assert before['regs'][r]==after['regs'][r],(name,'Masks',r)
                    # CUzeBox's fast PORTC output bypasses MEM_TRACE; use its
                    # per-clock beam buffer, plus executed OUT hit counts.
                    beam=emu.command('VIDEO_BEAM READ 0 1820')
                    target=bytes(v for i,v in enumerate(pixels) for _ in range(WIDTHS[i%8]))
                    assert bytes(beam['pixels'][299:1771])==target,(name,'Profile beam values')
                    assert beam['pixels'][1771:1776]==[0]*5
                    samples=[s for reply in emu.commands(f'READ_PROFILE {pc} {min(64,words-pc)}' for pc in range(0,words,64)) for s in reply['samples'] if s['hits']]
                    assert sum(s['cycles'] for s in samples)==elapsed
                    outputs=0
                    for s in samples:
                        opcode=int.from_bytes(program[2*s['pc']:2*s['pc']+2],'little')
                        if opcode&0xf800==0xb800 and ((opcode>>5)&0x30)|(opcode&15)==8:outputs+=s['hits']
                    assert outputs==257,(name,'Pixel OUT count',outputs)
                    row['idle_cycles']=sum(s['cycles'] for s in samples if int.from_bytes(program[2*s['pc']:2*s['pc']+2],'little') in (0,0xc000))
                    assert after['regs'][26]|after['regs'][27]<<8==pointer+len(packet)
                    count=len(rx_clocks)
                    assert after['regs'][21]==limit-count and after['regs'][30]|after['regs'][31]<<8==target_pointer+count
                    assert emu.memory('SRAM',target_pointer,128)==stream(cursor,count)+bytes([0xa7])*(128-count),(name,'Received bytes/guard')
                    cursor+=count;row['received_bytes']=count;row['spi_read_clocks']=rx_clocks

                measured[entry]=row
            assert emu.memory('SRAM',pointer,128)==data and emu.memory('SRAM',0x100,2048)==source
            profiles.append(dict(name=name,capacity=limit,packet_bytes=len(packet),entries=measured or {},draw_idle_cycles=row['idle_cycles']))
            if number%64==0:print(f'PASS: bounded SPI repeat raster profile {number+1}/{len(test_cases)}',flush=True)
        assert emu.memory('SPIRAM',0,len(external))==external
    native=[(p.stem,p,p.read_bytes()) for p in (archives[:1] if args.quick else archives)]
    if not args.quick:
        gray=bytearray(archives[0].read_bytes());gray[6]|=1
        native.append((archives[0].stem+'-grayscale',archives[0],bytes(gray)))
    for name,path,raw in native:
        colors=raw[16:48];mask=raw[6];packets=list(field_rows(raw,2))
        with session(args,elf,directory/name) as emu:
            stop(emu,'field_video_ready');write_memory(emu,'SRAM',0x100,source);palette(emu,colors,mask)
            if mask&224:
                results.append(dict(name=name,source=str(path.relative_to(ROOT)),mask=mask,unsupported_emphasis=True,rows=0));continue
            lut=emu.memory('SRAM',0x900,1025);arm(emu);emu.command('VIDEO_BEAM ENABLE');previous=None;cursor=0;field_received=0
            for y,(packet,palettes) in enumerate(packets):
                stop(emu,'spy_packed_hsync');pal=bytes(sum(palettes[i+j]<<(2*j) for j in range(4)) for i in range(0,16,4))
                pointer,data=install(emu,packet,pal)
                capacity=(y*37+11)%129;target_pointer=receive_target(emu,capacity);count=len(receives(packet,capacity))
                emu.command(f'RASTER_BREAK SET {y+9} 1800');emu.wait();beam=emu.command('VIDEO_BEAM READ 0 1820')
                logical=expected(expand(packet),pal,colors,mask)
                target=bytes(v for i,v in enumerate(logical) for _ in range(WIDTHS[i%8]))
                assert bytes(beam['pixels'][299:1771])==target,(path.stem,y,'Native repeat beam')
                assert beam['pixels'][1771:1800]==[0]*29
                if previous is not None:assert beam['line_start_abs']-previous==1820
                previous=beam['line_start_abs'];beam_pixels+=256
                assert emu.memory('SRAM',pointer,128)==data
                assert emu.memory('SRAM',target_pointer,128)==stream(cursor,count)+bytes([0xa7])*(128-count),(name,y,'Native row receive')
                assert emu.command('READ_REGS')['regs'][21]==capacity-count
                cursor+=count;field_received+=count
                emu.command('RASTER_BREAK CLEAR')
            assert emu.memory('SRAM',0x100,2048)==source and emu.memory('SRAM',0x900,1025)==lut
            assert emu.memory('SPIRAM',0,len(external))==external
            results.append(dict(name=name,source=str(path.relative_to(ROOT)),received_bytes=field_received,mask=mask,unsupported_emphasis=False,rows=240,packet_bytes=sum(len(p) for p,pal in packets)))
            print(f'PASS: native pixels with active bounded SPI {name}',flush=True)
    assert hashes=={p:h(ROOT/p) for p in paths} and deps=={p:h(p) for p in deps}
    report=dict(passed=True,scope=__doc__,sources=hashes,dependencies=deps,fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),
                profiles=profiles,profile_cases=len(profiles),fields=results,native_field_rows=sum(r['rows'] for r in results),beam_pixels=beam_pixels,
                hsync_clocks=159,prefix_clocks=75,draw_clocks=1506,source_ram_bytes_preserved=2048,lut_bytes_preserved=1025,
                masks_preserved=True,receiver_buffer_bytes=128,receiver_state_bytes=3,bounded_receive_capacity=128,invalid_capacities=[129,255],active_spi_shadow_reception_implemented=True,received_rows_feed_raster=False,active_spi_streaming_implemented=False,
                production_deadline_qualified=False,gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.quick else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--avr-prefix',default='avr-');p.add_argument('--quick',action='store_true');p.add_argument('--build-only',action='store_true');main(p.parse_args())
