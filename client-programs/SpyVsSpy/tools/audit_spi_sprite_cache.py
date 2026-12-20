#!/usr/bin/env python3
"""Measure SPI tile reads and audit exact composite reuse in native movement.

This is a host feasibility audit, not a runtime cache implementation or a 60fps
qualification. Cache keys use original OAM, admission, background and palette.
Cache hits are checked against the unmodified native renderer's actual bytes.
Lookup/key-generation overhead and cache-fill scheduling remain unmeasured.
"""
import argparse
from collections import OrderedDict,Counter
from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
from check_fat import build,write_memory
from emulator import Emulator
from mainloop_oracle import WorkEmulator
from rom import ROOT,Rom,source_rom,chr_pixels,write_if_changed


def digest(p):return sha256(Path(p).read_bytes()).hexdigest()


def transfer_cost(a):
    # Reuse the isolated, interrupt-disabled SDK-call fixture. No game memory
    # or production executable is modified by this transport benchmark.
    elf,sy=build(a,'spi-sprite-cost',('tests/frame_cache_fixture.S',str(Path(a.kernel).resolve()/'spiram.s')),
                ('-Wl,--undefined=SpiRamReadInto',))
    rows=[]
    with Emulator(a.emulator,elf.with_suffix('.uze'),elf.parent/'emulator') as e:
        def stop(n):
            e.command(f'RUN_TO {sy[n]//2}');e.wait();return e.command('READ_REGS')
        stop('cache_ready')
        data=bytes((i*73+59)&255 for i in range(512));write_memory(e,'SPIRAM',0x1c000,data)
        write_memory(e,'SRAM',sy['cache_target']&65535,struct.pack('<H',sy['SpiRamReadInto']//2))
        for size in (16,32,64,128,256,512):
            stop('cache_ready')
            regs={24:1,22:0,23:0xc0,20:0,21:2,18:size&255,19:size>>8}
            e.commands(f'WRITE_REG R{r} {v}' for r,v in regs.items())
            before=stop('SpiRamReadInto');after=stop('cache_done')
            assert e.memory('SRAM',0x200,size)==data[:size]
            rows.append(dict(bytes=size,callee_clocks=after['cycle']-before['cycle'],
                             with_call_clocks=after['cycle']-before['cycle']+4))
    return rows


class Cache:
    def __init__(self,capacity):
        self.capacity=capacity;self.data=OrderedDict();self.used=0
        self.hits=self.misses=self.evictions=self.flushes=0;self.maximum_used=0
    def clear(self):
        self.data.clear();self.used=0;self.flushes+=1
    def access(self,key,pixels):
        if key in self.data:
            old,cost=self.data.pop(key)
            assert old==pixels,'input-key collision changed native pixels'
            self.data[key]=(old,cost);self.hits+=1;return True
        self.misses+=1
        # An explicit full-key comparison is required. A hash alone is not
        # accepted as a correctness guarantee. Allow 8 bytes of entry metadata.
        cost=len(key)+32+8
        if cost>self.capacity:return False
        while self.used+cost>self.capacity:
            _,(_,removed)=self.data.popitem(last=False);self.used-=removed;self.evictions+=1
        self.data[key]=(pixels,cost);self.used+=cost;self.maximum_used=max(self.used,self.maximum_used)
        return False
    def result(self):
        return dict(capacity_bytes=self.capacity,hits=self.hits,misses=self.misses,
                    hit_fraction=self.hits/(self.hits+self.misses) if self.hits+self.misses else 0,
                    evictions=self.evictions,generation_flushes=self.flushes,
                    occupied_bytes=self.used,maximum_occupied_bytes=self.maximum_used)


def tile_key(pre,column,row,tiles):
    sx=16+column*8;sy=16+row*8+(8 if row>=12 else 0)
    height=16 if pre['control']&32 else 8;records=[]
    for i,(top,tile,attr,x) in enumerate(pre['oam']):
        first=top+1
        if top>=239 or x>=sx+8 or x+8<=sx or first>=sy+8 or first+height<=sy:continue
        visible=0
        for yy in range(sy,sy+8):
            if i not in pre['admitted'][yy]:continue
            ty=yy-first
            if attr&128:ty=height-1-ty
            index=((tile&254)+(ty>>3)+256*(tile&1)) if height==16 else tile+256*((pre['control']>>3)&1)
            for xx in range(max(x,sx),min(x+8,sx+8)):
                tx=xx-x
                if attr&64:tx=7-tx
                if tiles[index][(ty&7)*8+tx]:visible|=1<<(yy-sy);break
        if visible:records.append(bytes((tile,attr&0xe3,(x-sx)&255,(first-sy)&255,visible)))
    return bytes((pre['vram'][row*29+column],len(records)))+b''.join(records)


def main(a):
    elf=ROOT/'default/SpyRam13.elf';meta=json.loads((ROOT/'data/native/frame-ram13-build.json').read_text())
    assert digest(elf)==meta['elf_sha256']
    sources={p:digest(ROOT/p) for p in ('tools/audit_spi_sprite_cache.py','tests/frame_cache_fixture.S',
        'default/SpyRam13.elf','default/SpyRam13.uze','data/native/frame-ram13-build.json')}
    sources[str(Path(a.kernel).resolve()/'spiram.s')]=digest(Path(a.kernel).resolve()/'spiram.s')
    transfers=transfer_cost(a);read32=next(r['with_call_clocks'] for r in transfers if r['bytes']==32)
    sy={p[2]:int(p[0],16) for line in subprocess.check_output([a.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    tiles=chr_pixels(Rom.read(source_rom()).chr);caches=[Cache(n*1024) for n in (4,8,16,24,30)]
    d=ROOT/'data/analysis/spi-sprite-cache';frames=[];epoch=None;key_sizes=Counter()
    # Both actors retrace a short route inside their rooms. The second outward
    # pass distinguishes warm-cache reuse from first-visit movement.
    schedule=[(0,0)]*4+[(128,64)]*24+[(64,128)]*24+[(128,64)]*24+[(64,128)]*24+[(0,0)]*4
    with WorkEmulator(a.emulator,elf.with_suffix('.uze'),d/'emulator',filename='SpyVsSpy.uze') as e:
        def stop(n):
            e.command(f'RUN_TO {sy[n]//2}');e.wait();r=e.command('READ_REGS');assert r['pc']&32767==sy[n]//2;return r
        def ram(address,n):
            out=b''
            while n:
                count=min(n,4096-(address&4095));out+=e.memory('SRAM',address&4095,count);address+=count;n-=count
            return out
        def byte(n):return ram(sy[n]&65535,1)[0]
        stop('main');e.command('SD_RESET');stop('spy_frame_initialized')
        e.command(f"BREAK SET {sy['spy_r13_sprites']//2}");e.command(f"BREAK SET {sy['spy_frame_failed']//2}")
        for number,pads in enumerate(schedule):
            row=dict(index=number,previous_pads=list(schedule[number-1] if number else (0,0)),changed=False,tiles=0,
                     cache_hits=[0]*len(caches),cache_misses=[0]*len(caches))
            while True:
                e.command(f"RUN_TO {sy['spy_frame_published']//2}");e.wait();r=e.command('READ_REGS');pc=r['pc']&32767
                if pc==sy['spy_frame_published']//2:break
                assert pc==sy['spy_r13_sprites']//2,('native failed or unexpected stop',r)
                native=ram(0x100,3228);bg=byte('spy_m13_bg_count');oam=ram(0xd9c,256)
                oam=[tuple(oam[i:i+4]) for i in range(0,256,4)]
                control,mask=r['regs'][24],r['regs'][22];height=16 if control&32 else 8
                pre=dict(vram=native[2304:2304+725],oam=oam,control=control,admitted={})
                for y in (*range(16,112),*range(120,216)):
                    pre['admitted'][y]=set([i for i,s in enumerate(oam) if s[0]<239 and s[0]+1<=y<s[0]+1+height][:8]) if mask&16 else set()
                new_epoch=bytes((control,mask,bg))+native[:bg*32]+pre['vram']+native[2048:2274]+native[2302:2304]+ram(sy['spy_r13_colors']&65535,16)
                if epoch!=new_epoch:
                    for cache in caches:cache.clear()
                    epoch=new_epoch
                keep=byte('spy_r13_keep_hud')
                e.command(f"BREAK CLEAR {sy['spy_r13_sprites']//2}");stop('spy_r13_blit_done')
                assert byte('spy_r13_status')==0,'native tile exhaustion in audit'
                count=byte('spy_r13_restore_count');restore=ram(0xcd8,count*3);pixels=ram(0x100,2048)
                row['changed']=True
                for index in range(keep,count):
                    address=restore[index*3]+restore[index*3+1]*256
                    offset=address-0xa00;rr,cc=divmod(offset,29)
                    assert 0<=rr<24 and 0<=cc<28
                    assert restore[index*3+2]==pre['vram'][offset]
                    key=tile_key(pre,cc,rr,tiles);output=pixels[(bg+index)*32:(bg+index+1)*32]
                    key_sizes[len(key)]+=1;row['tiles']+=1
                    for n,cache in enumerate(caches):
                        hit=cache.access(key,output);row['cache_hits' if hit else 'cache_misses'][n]+=1
                e.command('STEP_INTO');e.wait();e.command(f"BREAK SET {sy['spy_r13_sprites']//2}")
            row['positions']=list(ram(0xd9c+0x1e,2)+ram(0xd9c+0x3e,2))
            frames.append(row)
            if number%16==0 or number+1==len(schedule):print('Cache audit',number+1,'/',len(schedule),'tiles',row['tiles'],'hits',row['cache_hits'],flush=True)
            e.command(f'SET_INPUT 0 {pads[0]} 1000000');e.command(f'SET_INPUT 1 {pads[1]} 1000000')
            e.command('STEP_INTO');e.wait()
    assert all(digest(Path(p) if Path(p).is_absolute() else ROOT/p)==v for p,v in sources.items())
    report=dict(passed=True,scope=__doc__,sources=sources,spi_read_costs=transfers,read32_with_call_clocks=read32,
                fields=len(frames),changed_frames=sum(f['changed'] for f in frames),
                composite_tiles=sum(f['tiles'] for f in frames),key_length_histogram=key_sizes,
                caches=[c.result() for c in caches],frames=frames,lookup_and_key_cost_qualified=False,
                worst_case_60fps_qualified=False,runtime_cache_implemented=False)
    write_if_changed(d/'report.json',json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k not in ('frames','sources')},indent=2),flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True)
    p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
