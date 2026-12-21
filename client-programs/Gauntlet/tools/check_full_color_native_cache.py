"""Exercise selective native SRAM reloads in the real 256K cartridge.

Independent byte oracles cover every borrowed band, retired dictionaries,
full LUT loads and modal invalidation; no rendered-picture oracle is relaxed.
"""
import hashlib,json,sys
from emulator_calls import Calls,ROOT

GAME=ROOT/'build/full-color-256k/game'
OUT=ROOT/'build/full-color-256k/native-cache-check'
BASE=97088
LUT=209920+13104


def main():
    full_page_mark='--full-page-mark' in sys.argv
    OUT.mkdir(parents=True,exist_ok=True)
    report=dict(passed=False,full_page_mark=full_page_mark,cartridge_sha256=hashlib.sha256((GAME/'GAUNT256.UZE').read_bytes()).hexdigest(),cases=[])
    nes=bytes((i*73+(i>>4)*19+31)&255 for i in range(0x680))
    shadow=bytes((i*47+(i>>3)+129)&255 for i in range(3072))
    expected={6:nes[0x380:0x3c0],7:nes[0x3c0:0x400],
              8:nes[:8]+nes[0x60:0x88]+nes[0xc0:0xc8],9:nes[0x100:0x120],
              10:nes[0x500:0x540],11:nes[0x540:0x580],
              12:nes[0x600:0x640],13:nes[0x640:0x680]}
    with Calls(GAME,OUT/'emulator',spiram_pages_mode=4,rom_name='GAUNT256.UZE') as c:
        c.api.commands(['WRITE_MEM IO 95 0','WRITE_MEM IO 129 0'])
        assert c.call('SpiRamInitGetSize')[0]==4
        hb=c.sym['hero_background']&4095
        def context(first,used=0,page=0,next_code=256):
            data=bytearray(16);data[4:6]=used.to_bytes(2,'little');data[8:10]=next_code.to_bytes(2,'little');data[10]=first;data[11]=page
            c.write('SRAM',hb,data)
        def mark():return c.api.memory('SRAM',hb+16,1)[0]
        def verify(label):
            for page,data in expected.items():
                assert c.api.memory('SRAM',page*256+136,len(data))==data,(label,page)
        def corrupt():
            for page,data in expected.items():c.write('SRAM',page*256+136,bytes(v^255 for v in data))
        c.write('SPIRAM',BASE,nes);c.write('SPIRAM',LUT,shadow)
        # Direct pair transfer: absent, first-only and both-band paths. The
        # surrounding bytes and r0 must survive each internal helper call.
        for first,offset in ((6,0x380),(10,0x500),(12,0x600)):
            for high in range(14):
                for page in (first,first+1):c.write('SRAM',page*256+135,b'\xa5'*66)
                c.write('SRAM',hb+16,bytes([high]));c.api.command('WRITE_REG R0 3')
                _,cycles=c.call('FullColorWordCachePair',[(24,(BASE+offset)&65535,2),(22,first*256+136,2),(20,3,1)])
                assert c.api.command('READ_REGS')['regs'][0]==3,'Pair must preserve native mode'
                for page in (first,first+1):
                    data=expected[page] if high>=page else b'\xa5'*64
                    assert c.api.memory('SRAM',page*256+135,66)==b'\xa5'+data+b'\xa5',('pair',first,high,page)
                report['cases'].append(dict(pair=first,high=high,cycles=cycles))
        # Actual native entry point after live LUT repair. Cover every static
        # boundary and every dynamic last-page boundary, including used>255.
        for first,used,page in [(n,0,0) for n in range(13)]+[(4,u,p) for u in (1,256) for p in range(12)]:
            context(first,used,page)
            _,full=c.call('NesCache',[(24,1,1)]);assert mark()==0
            c.call('FullColorWordLutRepairLive',[(24,hb,2)])
            logical=page if used else first-1
            high=min(13,logical+2) if logical>=4 else 0
            assert mark()==high,('repair mark',first,used,page,mark(),high)
            _,selective=c.call('NesCache',[(24,2,1)]);verify(('live',first,used,page))
            assert mark()==high
            if high<12:assert selective<full,('expected saved transfers',high,selective,full)
            c.call('NesCache',[(24,0,1)]);assert mark()==0
            report['cases'].append(dict(first=first,used=used,page=page,high=high,full_cycles=full,selective_cycles=selective))
        # New allocations can end before the borrowed band starts. No
        # repair runs between this allocation and the native reload.
        for page in range(4,12):
            for end in (0,1,132,133,135,136,137,199,200,255,256):
                context(4);c.call('NesCache',[(24,1,1)])
                logical=page-(end<=136);dirty_high=logical+2 if logical>=4 else 0
                high=page+2 if full_page_mark else dirty_high
                for p,native in expected.items():
                    if p<=dirty_high:c.write('SRAM',p*256+136,bytes(v^255 for v in native))
                context(4,1,page,end)
                c.api.command('WRITE_REG R0 77')
                _,mark_cycles=c.call('FullColorWordCacheMark',[(24,hb,2)])
                assert c.api.command('READ_REGS')['regs'][0]==77,'Mark must preserve native mode'
                assert mark()==high,('partial allocation mark',page,end,mark(),high)
                _,native_cycles=c.call('NesCache',[(24,2,1)]);verify(('partial native',page,end));assert mark()==high
                report['cases'].append(dict(partial_page=page,next_code=end,high=high,mark_cycles=mark_cycles,native_cycles=native_cycles))
        # Allocation after the repair must supplement the recorded highwater.
        for page in range(4,12):
            context(4);c.call('NesCache',[(24,1,1)]);corrupt()
            context(4,1,page)
            # Only pages through the new allocation may have been overwritten.
            for p,data in expected.items():
                if p>page+2:c.write('SRAM',p*256+136,data)
            c.call('NesCache',[(24,2,1)]);verify(('late allocation',page));assert mark()==page+2
            report['cases'].append(dict(late_allocation=page))
        # Retirement must remember older, higher pages after used/page reset.
        c.write('SPIRAM',209920+16176,b'\0\0\xff\0'*2048)
        for page in range(4,12):
            context(4,1,page);c.call('NesCache',[(24,1,1)])
            # Simulate newly allocated DAC words after the last repair.
            for p,data in expected.items():
                if p<=page+2:c.write('SRAM',p*256+136,bytes(v^255 for v in data))
            assert mark()==0
            c.call('FullColorWordComposeReset',[(24,hb,2)])
            # A later, smaller epoch must not lower the retired-page mark.
            context(4,1,4)
            c.call('FullColorWordComposeReset',[(24,hb,2)])
            assert mark()==page+2 and c.api.memory('SRAM',hb+4,2)==b'\0\0'
            c.call('NesCache',[(24,2,1)]);verify(('retired',page))
            report['cases'].append(dict(retired=page))
        # Partial-page retirement must preserve every actually borrowed
        # band through a smaller subsequent epoch and eventual native reload.
        for page in range(4,12):
            for end in (136,137):
                context(4);c.call('NesCache',[(24,1,1)])
                logical=page-(end<=136);dirty_high=logical+2 if logical>=4 else 0
                high=page+2 if full_page_mark else dirty_high
                for p,native in expected.items():
                    if p<=dirty_high:c.write('SRAM',p*256+136,bytes(v^255 for v in native))
                context(4,1,page,end);c.call('FullColorWordComposeReset',[(24,hb,2)])
                assert mark()==high,('partial retirement',page,end,mark(),high)
                context(4,1,4,0);c.call('FullColorWordComposeReset',[(24,hb,2)])
                assert mark()==high,'Smaller epoch lowered partial retirement mark'
                c.call('NesCache',[(24,2,1)]);verify(('partial retirement reload',page,end))
                report['cases'].append(dict(retired_partial_page=page,next_code=end,high=high))
        # A full LUT reload dirties all bands regardless of the current epoch.
        context(0);c.call('NesCache',[(24,1,1)])
        c.call('FullColorWordLutLoad');assert mark()==13
        c.call('NesCache',[(24,2,1)]);verify('full LUT')
        report['cases'].append(dict(full_lut=True))
        # Modal/native scratch ownership is independent of word live pages.
        for prefix in (1,8,40,64,255):
            context(0);c.call('NesCache',[(24,1,1)]);corrupt();c.put('nes_cache_prefix',prefix)
            c.call('NesCache',[(24,2,1)]);verify(('modal',prefix));assert mark()==0
            assert c.api.memory('SRAM',c.sym['nes_cache_prefix']&4095,1)==b'\0'
            report['cases'].append(dict(modal_prefix=prefix))
        # Game-state changes must survive clean-header reuse as well as dirty
        # reloads. Zero-page writes are committed by mode0; heads mirror SPI.
        for high in (0,6,7,8,9,13):
            c.write('SPIRAM',BASE,nes);context(0);c.call('NesCache',[(24,1,1)])
            updated={page:bytearray(data) for page,data in expected.items()}
            for address,page,offset in ((0,8,0),(0x60,8,8),(0x100,9,0)):
                value=(high*17+address+97)&255
                c.call('NesWriteSlow',[(24,address,2),(22,value,1)])
                updated[page][offset]=value
            c.call('NesCache',[(24,0,1)]);assert mark()==0
            for address,page,offset in ((0,8,0),(0x60,8,8),(0x100,9,0)):
                assert c.api.memory('SPIRAM',BASE+address,1)==bytes([updated[page][offset]]),'Native writeback lost state'
            for page,data in updated.items():
                if page<=high:c.write('SRAM',page*256+136,bytes(v^255 for v in data))
            c.write('SRAM',hb+16,bytes([high]))
            c.call('NesCache',[(24,2,1)])
            for page,data in updated.items():
                assert c.api.memory('SRAM',page*256+136,len(data))==data,('Latest native state',high,page)
            report['cases'].append(dict(native_state_changes=True,high=high))
        report['minimum_stack_guard']=c.minimum_guard
    report['passed']=True
    (OUT/'result.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()
