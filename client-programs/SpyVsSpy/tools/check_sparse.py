#!/usr/bin/env python3
"""Compare native lossless sparse composition/packing with original-ROM pixels.

Uses live full source RAM and SPI NT/CHR inputs. Covers pixel identities,
opacity, ownership, palette metadata, first-eight admission and packed bytes.
No active scanout, source-clock placement or field deadline is established.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import random
import subprocess
from audit_reference import picture
from check_fat import build,write_memory
from mainloop_oracle import WorkEmulator
from rom import ROOT,Rom,chr_pixels,source_rom,write_if_changed
from sparse_format import pair_tables,unpack
from nes_colors import NES_REFERENCE_RGB
from title_assets import dac


def reference_line(tiles,cpu,ppu,y):
    """Independent per-pixel selection, without native flag/loop structure."""
    control,mask=cpu[:2];base=0x2000+(control&1)*1024
    height=16 if control&32 else 8
    sprites=[cpu[0x200+i:0x204+i] for i in range(0,256,4) if cpu[0x200+i]<y<cpu[0x200+i]+height+1][:8] if mask&16 else []
    palette_row=bytes((ppu[base+960+(y//32)*8+x//32] >> ((y//16%2)*4+(x//16%2)*2))&3 for x in range(0,256,16))
    pixels=bytearray();codes=bytearray()
    for x in range(256):
        bg=0
        if mask&8 and (x>=8 or mask&2):
            tile=((control>>4)&1)*256+ppu[base+(y//8)*32+x//8]
            bg=tiles[tile][y%8*8+x%8]
        identity=bg;owned=False
        for top,tile,attr,left in sprites:
            if not left<=x<left+8 or x<8 and not mask&4:continue
            sx=x-left;sy=y-top-1
            if attr&64:sx=7-sx
            if attr&128:sy=height-1-sy
            if height==16:index=(tile&1)*256+(tile&254)+sy//8
            else:index=((control>>3)&1)*256+tile
            value=tiles[index][sy%8*8+sx]
            if value:
                owned=True
                if not(attr&32 and bg):identity=4+(attr&3)*3+value-1
                break
        pixels.append(identity|(64 if bg else 0)|(128 if owned else 0))
        palette_index=(palette_row[x//16]*4+identity if identity else 0) if identity<4 else 17+((identity-4)//3)*4+(identity-4)%3
        code=ppu[0x3f00+palette_index]&63
        codes.append(code)
    return bytes(pixels),palette_row,len(sprites),bytes(codes)


def packed(pixels):
    encode,_=pair_tables();mask=0;body=bytearray()
    for cell in range(32):
        row=bytes(p&15 for p in pixels[cell*8:cell*8+8]);full=any(v>=4 for v in row)
        if full:mask|=1<<cell
        pairs=bytes(encode[row[i]|row[i+1]<<4] for i in range(0,8,2))
        if full:body.extend(pairs)
        else:body.extend(pairs[i]|pairs[i+1]<<4 for i in (0,2))
    return mask.to_bytes(4,'little')+body


def palette_lut(palette,mask):
    _,vertices=pair_tables();pages=bytearray()
    for p in range(4):
        colors=[palette[0],*palette[p*4+1:p*4+4],*(palette[16+q*4+v] for q in range(4) for v in range(1,4))]
        pages.extend(dac(NES_REFERENCE_RGB[colors[i]&(48 if mask&1 else 63)]) for i in vertices[:-1])
    pages.append(dac(NES_REFERENCE_RGB[palette[0]&(48 if mask&1 else 63)]))
    return bytes(pages)


def scenes(rom,reference):
    rng=random.Random(0x53504152);rows=[];hashes={}
    for control,mask in ((0x80,30),(0x91,30),(0x9a,30),(0x83,0),(0x98,24),(0x90,8),(0x88,16),(0xa0,30),(0xb9,30)):
        cpu=bytearray(rng.randbytes(2048));cpu[:2]=bytes([control,mask])
        for i in range(64):
            # Eight sprites in each height band, straddling cell boundaries;
            # all 64 can compose far more than 55 cells over one field.
            top=(i//8)*24+7
            cpu[0x200+i*4:0x204+i*4]=bytes([top,(i*17+13)&255,((i&3)|((i>>2)&3)*64),7+(i%8)*16])
        ppu=bytearray(16384)
        for nt in range(2):
            ppu[0x2000+nt*1024:0x2400+nt*1024]=rng.randbytes(1024)
            ppu[0x2800+nt*1024:0x2c00+nt*1024]=ppu[0x2000+nt*1024:0x2400+nt*1024]
        ppu[0x3f00:0x3f20]=bytes(i&63 for i in range(32))
        for i in range(0,32,4):ppu[0x3f00+i]=15
        rows.append((f'synthetic-{control:02x}-{mask:02x}',bytes(cpu),bytes(ppu)))
    # More than eight opaque/transparent/off-right records on a scanline,
    # including ownership by a behind-BG sprite blocking a later front sprite.
    for mask in (0,8,16,24,30,0xff):
        cpu=bytearray(2048);cpu[:2]=bytes([0x98,mask])
        for i in range(64):cpu[0x200+i*4:0x204+i*4]=bytes([31,(i*53)&255,32 if i%3==0 else (i&3),0 if i<3 else 249 if i<9 else 80])
        ppu=bytearray(16384);ppu[0x2000:0x2400]=bytes((i*37)&255 for i in range(1024));ppu[0x3f00:0x3f20]=bytes(range(32))
        rows.append((f'admission-{mask:02x}',bytes(cpu),bytes(ppu)))
    tiles=chr_pixels(rom.chr)
    tile,_=next((i,y) for i,t in enumerate(tiles) for y in range(8) if all(t[y*8:y*8+8]))
    cpu=bytearray(2048);cpu[:2]=bytes([128|((tile//256)<<3),20])
    for i in range(64):cpu[0x200+i*4:0x204+i*4]=bytes([i//8*24+7,tile&255,i&3,7+i%8*16])
    ppu=bytearray(16384);ppu[0x3f00:0x3f20]=bytes(range(32))
    rows.append(('maximum-line-capacity',bytes(cpu),bytes(ppu)))
    if reference:
        directory=Path(reference).resolve();metadata=json.loads((directory/'report.json').read_text());assert metadata['rom_sha256']==rom.digest
        for name in sorted({Path(p).stem for p in metadata['captures']}):
            values=[]
            for ext in ('cpu','ppu'):
                key=name+'.'+ext;raw=(directory/key).read_bytes();assert sha256(raw).hexdigest()==metadata['captures'][key]
                hashes[str((directory/key).relative_to(ROOT))]=sha256(raw).hexdigest();values.append(raw)
            rows.append(('captured-'+name,values[0][:2048],values[1]))
    return rows,hashes


def main(args):
    rom=Rom.read(source_rom());tiles=chr_pixels(rom.chr);directory=ROOT/'data/tests/sparse';directory.mkdir(parents=True,exist_ok=True)
    sources=('src/sparse_line.S','src/sparse_encode.S','src/sparse_palette.S','tests/sparse_fixture.S')
    kernel=Path(args.kernel).resolve()/'spiram.s'
    elf,symbols=build(args,'sparse',(*sources,str(kernel)),('-Wl,-Tdata=0x800900',))
    rows,captures=scenes(rom,args.reference)
    if args.limit:rows=rows[:args.limit]
    paths=(*sources,'src/sparse_config.h','src/resident_state.h','src/ppu_config.h','src/storage_config.h',
        'tools/check_sparse.py','tools/sparse_format.py','tools/audit_reference.py','tools/assets.py',
        'data/sparse/pair-encode.bin','data/sparse/pair-vertices.bin','data/sparse/palette-indices.bin','data/sparse/metadata.json','data/stream/config.inc',
        'data/stream/nes-dac.bin','tools/nes_colors.py','tools/title_assets.py')
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths};hashes.update(captures)
    payload=(ROOT/'data/SpyVsSpy.dat').read_bytes();a=lambda name:symbols[name]&65535;pair_encode,_=pair_tables()
    checks=[];encodes=0;pixels=0;replays=0;cycles=[];abi=set();maximum=0;modified=set()
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),directory/'emulator') as emu:
        def stop(name):emu.command(f'RUN_TO {symbols[name]//2}');emu.wait()
        stop('sparse_ready');write_memory(emu,'SPIRAM',0,payload)
        # Deliberately stale external source OAM must never feed composition.
        stale=bytes([0xa7])*2048;write_memory(emu,'SPIRAM',0x10000,stale)
        guards=[]
        for region,start,size in (('SRAM',a('sparse_guard'),16),
            ('SRAM',a('__bss_end'),0x1000-a('__bss_end')),('SPIRAM',len(payload),0x10000-len(payload)),
            ('SPIRAM',0x10800,0x4800),('SPIRAM',0x15824,0x20000-0x15824)):
            data=bytes((i*73+(i>>8)+19)&255 for i in range(start,start+size));write_memory(emu,region,start,data);guards.append((region,start,data))
        seed=bytes((i*31+67)&255 for i in range(278));last_composed=None
        def invoke(kind,initial,control=0,mask=0,y=0,entry=None):
            nonlocal replays,last_composed
            stop('sparse_run');write_memory(emu,'SRAM',a('sparse_workspace'),initial)
            write_memory(emu,'SRAM',a('sparse_kind'),bytes([kind,control,mask,y]))
            target=entry or ('spy_sparse_line' if kind==0 else 'spy_sparse_palette' if kind==2 else 'spy_sparse_encode')
            stop(target);before=emu.command('READ_REGS')
            # Successful packing is destructive. Observe all 256 original
            # identity/opacity/ownership bytes before that operation, then
            # run to the caller PC captured before any saved-register pushes.
            return_pc=int.from_bytes(emu.memory('SRAM',(before['sp']+1)&4095,2),'big')
            last_composed=None
            if kind==0 and y<240:
                stop('spy_sparse_line_composed');last_composed=emu.memory('SRAM',a('sparse_workspace'),256)
            emu.command(f'RUN_TO {return_pc}');emu.wait();after=emu.command('READ_REGS')
            for r in (*range(2,18),28,29):assert before['regs'][r]==after['regs'][r],(target,'ABI',r)
            assert after['regs'][1]==0;abi.add(target)
            elapsed=after['cycle']-before['cycle'];stop('sparse_done')
            status,length=emu.memory('SRAM',a('sparse_status'),2);out=emu.memory('SRAM',a('sparse_workspace'),278)
            stop('sparse_run');write_memory(emu,'SRAM',a('sparse_workspace'),initial)
            if last_composed is not None:
                stop('spy_sparse_line_composed');assert emu.memory('SRAM',a('sparse_workspace'),256)==last_composed
            stop('sparse_done');assert emu.memory('SRAM',a('sparse_workspace'),278)==out
            assert emu.memory('SRAM',a('sparse_status'),2)==bytes([status,length]);replays+=1
            return status,length,out,elapsed
        # Encoder alone: every ordered pair, boundary masks, maximum capacity,
        # and rejection before touching an over-capacity output buffer.
        rng=random.Random(0x50414952)
        patterns=[]
        for pair in range(256):
            row=bytearray(256);cell=pair%32;row[cell*8:cell*8+2]=bytes([pair&15,pair>>4]);patterns.append((f'pair-{pair}',row))
        # The first output starts four bytes into the input. Exercise all
        # pairs throughout cell0 to catch stores into its unread second half.
        for pair in range(256):
            row=bytearray(rng.randrange(4) for _ in range(256))
            row[:8]=bytes([pair&15,pair>>4])*4
            patterns.append((f'in-place-first-cell-{pair}',row))
        for count in (0,1,8,15,16,17,31,32):
            row=bytearray(rng.randrange(4) for _ in range(256))
            for cell in range(count):row[cell*8+(cell%8)]=4+cell%12
            patterns.append((f'capacity-{count}',row))
        for name,row in patterns:
            initial=bytearray(seed);initial[:256]=bytes(v|((i&3)<<6) for i,v in enumerate(row))
            status,length,out,elapsed=invoke(1,initial)
            full=sum(any(v&12 for v in row[c*8:c*8+8]) for c in range(32))
            if full>16:assert status==1 and length==0 and out==initial,(name,'Atomic encoding failure')
            else:
                expected=packed(row);assert status==0 and length==len(expected)
                assert out[:length]==expected and out[length:276]==initial[length:276]
                assert out[276]==length and out[277]==initial[277]
                assert unpack(expected)==bytes(row)
            encodes+=1
        palette_cases=0;last_lut=bytes((i*31+7)&255 for i in range(1025));write_memory(emu,'SRAM',a('sparse_lut_guard'),last_lut)
        for offset in range(64):
            palette=bytes((offset+i*17)&255 for i in range(32));write_memory(emu,'SPIRAM',0x15800,palette)
            for mask in (0,1):
                status,length,out,_=invoke(2,seed,mask=mask);gold=palette_lut(palette,mask)
                assert status==0 and length==0 and out==seed
                assert emu.memory('SRAM',a('sparse_lut_guard'),1025)==gold
                last_lut=gold;palette_cases+=1
        for mask in (32,64,96,128,160,192,224,255):
            status,length,out,_=invoke(2,seed,mask=mask)
            assert status==1 and length==0 and out==seed
            assert emu.memory('SRAM',a('sparse_lut_guard'),1025)==last_lut;palette_cases+=1
        for name,cpu,ppu in rows:
            write_memory(emu,'SRAM',0x100,cpu[:2048]);video=ppu[0x2000:0x2800]+ppu[0x3f00:0x3f20]+bytes([cpu[1],0,0,0])
            write_memory(emu,'SPIRAM',0x15000,video);legacy=None
            status,length,out,_=invoke(2,seed,mask=cpu[1])
            assert out==seed and length==0
            if cpu[1]&224:assert status==1
            else:
                assert status==0;last_lut=palette_lut(ppu[0x3f00:0x3f20],cpu[1]);palette_cases+=1
            assert emu.memory('SRAM',a('sparse_lut_guard'),1025)==last_lut
            if not(cpu[0]&32 or cpu[1]&0xe1):legacy=picture(tiles,cpu,ppu)[1]
            scene_cells=set();scene_colors=set();frame=bytearray();max_line=0
            for y in range(240):
                expected,palettes,admitted,codes=reference_line(tiles,cpu,ppu,y)
                if legacy is not None:assert codes==legacy[y*256:(y+1)*256],(name,y,'Independent reference disagreement')
                status,length,out,elapsed=invoke(0,seed,cpu[0],cpu[1],y)
                assert status==0,(name,y,'Native status',status)
                assert last_composed==expected,(name,y,'Pixels/opacity/owner',[(x,a,b) for x,(a,b) in enumerate(zip(last_composed,expected)) if a!=b][:16])
                assert out[256:272]==palettes and out[277]==admitted,(name,y,'Palette/admission')
                gold=packed(expected);assert length==len(gold) and out[:length]==gold and out[276]==length,(name,y,'Encoded stream')
                assert out[length:256]==expected[length:],(name,y,'Unwritten input tail')
                identities=unpack(out[:length]);assert identities==bytes(v&15 for v in expected)
                if not cpu[1]&224:
                    decoded=bytes(last_lut[palettes[x//16]*256+pair_encode[identities[x]&15|(identities[x+1]&15)<<4]+k]
                                  for x in range(0,256,2) for k in (0,1))
                    expected_dac=bytes(dac(NES_REFERENCE_RGB[c&(48 if cpu[1]&1 else 63)]) for c in codes)
                    assert decoded==expected_dac,(name,y,'Native LUT/pair DAC pixels')
                mask=int.from_bytes(gold[:4],'little');assert mask.bit_count()<=16
                scene_cells.update((x//8,y//8) for x,v in enumerate(identities) if v>=4)
                scene_colors.update(codes)
                frame.extend(gold);pixels+=256;cycles.append(elapsed);max_line=max(max_line,length)
            assert emu.memory('SRAM',0x100,2048)==cpu[:2048] and emu.memory('SPIRAM',0x15000,2084)==video
            assert emu.memory('SRAM',a('sparse_lut_guard'),1025)==last_lut
            checks.append(dict(name=name,lines=240,pixels=61440,composite_cells=len(scene_cells),visible_source_color_codes=sorted(scene_colors),max_line_bytes=max_line,
                encoded_field_bytes=len(frame),encoded_field_sha256=sha256(frame).hexdigest()))
            maximum=max(maximum,max_line);modified.update(scene_cells)
            print(f'PASS: sparse frame {name}: {len(scene_cells)} composite cells, line {max_line} bytes, field {len(frame)} bytes',flush=True)
        for y in (240,255):
            status,length,out,_=invoke(0,seed,y=y);assert status==2 and length==0 and out==seed
        for region,start,data in guards:assert emu.memory(region,start,len(data))==data,('Guard',region,hex(start))
        assert emu.memory('SPIRAM',0,len(payload))==payload and emu.memory('SPIRAM',0x10000,2048)==stale
        assert emu.memory('SRAM',0x100,2048)==rows[-1][1][:2048]
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    report=dict(passed=True,scope=__doc__,rom_sha256=rom.digest,frames=len(rows),lines=len(rows)*240,
        encoder_cases=encodes,palette_cases=palette_cases,pixels_compared=pixels,snapshot_replays=replays,workspace_bytes=278,
        first_cell_alias_cases=256,pre_encoding_identity_bytes_verified=True,in_place_packing_verified=True,
        source_ram_bytes=2048,reserved_lut_bytes=1025,maximum_line_bytes_observed=maximum,
        selected_native_line_cycle_range=[min(cycles),max(cycles)],sources=hashes,call_saved_apis=sorted(abi),
        fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),kernel_spiram_sha256=sha256(kernel.read_bytes()).hexdigest(),
        all_palette_identities_preserved=True,grayscale_lut_verified=True,emphasis_calibration_implemented=False,
        global_ram_tile_limit=False,live_source_oam_verified=True,
        source_and_external_memory_unchanged=True,scanout_implemented=False,production_deadline_qualified=False,results=checks)
    write_if_changed(directory/('quick-report.json' if args.limit else 'report.json'),json.dumps(report,indent=2)+'\n')
    print(f'PASS: sparse composition {len(rows)} frames / {pixels} pixels; {encodes} encoder cases',flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--avr-prefix',default='avr-');p.add_argument('--reference');p.add_argument('--limit',type=int);main(p.parse_args())
