"""Real SPI/cache equivalence for every reusable sprite prefix."""
import json
from emulator_calls import Calls,ROOT,OUT
folder=ROOT/'build/deadline-optimization/cache-prefix'
with Calls(OUT,folder) as c:
    c.call('SpiRamInitGetSize');c.api.command('WRITE_MEM IO 95 0')
    address=c.sym['s240_cache'];cases=0
    bands=[(552,0,8),(560,0x60,40),(600,0xc0,8),(808,0x100,32),
           (40,0x380,64),(296,0x3c0,64),(1064,0x500,64),(1320,0x540,64),(1576,0x600,64),(1832,0x640,64)]
    for prefix in list(range(65))+[65,104,255]:
        image=bytes((i*173+(i>>8)*31+prefix)&255 for i in range(2048))
        c.write('SPIRAM',97088,image);c.write('SRAM',address,bytes([165])*1952)
        c.call('NesCache',[(24,1,1)])
        cache=bytearray(c.api.memory('SRAM',address,1952))
        for row in range(8):
            for i in range(min(prefix+40,104)):cache[row*256+i]=(row*31+i*17)&255
        c.write('SRAM',address,cache)
        for dest,src,n in bands:cache[dest:dest+n]=image[src:src+n]
        c.put('nes_cache_prefix',prefix);c.call('NesCache',[(24,2,1)])
        assert c.api.memory('SRAM',address,1952)==cache,prefix
        assert c.api.memory('SRAM',c.sym['nes_cache_prefix'],1)==b'\0'
        assert c.api.memory('SPIRAM',97088,2048)==image
        cases+=1
    for old in [0,8,32,64,255]:
        for count in range(27):
            c.put('nes_cache_prefix',old);c.put('sprite_count',count)
            c.write('SRAM',c.sym['sprite_cells'],bytes(39));c.call('PlayerSpritesRestore')
            expected=max(old,max(0,min(count*4-40,64))) if old<64 and count else old
            assert c.api.memory('SRAM',c.sym['nes_cache_prefix'],1)==bytes([expected]),(old,count)
            assert c.api.memory('SRAM',c.sym['sprite_count'],1)==b'\0'
            cases+=1
    # Dynamic accessors must share the same mapping as every constant C read.
    addresses=list(range(8))+[0x5f]+list(range(0x60,0x88))+list(range(0xc0,0xc8))+[0xdc]+list(range(0x100,0x120))+list(range(0x380,0x480))+list(range(0x500,0x580))+list(range(0x600,0x680))
    def mapped(a):
        if a<256:
            offset=a if a<8 else 57 if a==0xdc else a-0xc0+48 if a>=0xc0 else 56 if a==0x5f else a-0x60+8
            return 552+offset
        if a<0x120:return 808+(a&31)
        return 40+2*((a>>8)-3)*256+((a>>6)&1)*256+(a&63)
    for a in addresses:
        kind=0x400<=a<0x480;old=(a*17+31)&255;spi=97088+a
        if not kind:c.write('SRAM',address+mapped(a),bytes([old]))
        c.write('SPIRAM',spi,bytes([old if kind else old^255]))
        assert c.call('NesReadSlow',[(24,a,2)])[0]==old,hex(a)
        for value in [old,old^165]:
            before=c.api.memory('SPIRAM',spi,1)[0]
            c.call('NesWriteSlow',[(24,a,2),(22,value,1)])
            if not kind:assert c.api.memory('SRAM',address+mapped(a),1)==bytes([value]),hex(a)
            mirror=kind or (value!=old and 0x100<=a<0x600)
            assert c.api.memory('SPIRAM',spi,1)==bytes([value if mirror else before]),hex(a)
        cases+=1
    r=dict(passed=True,cases=cases,full_cache_and_spi_unchanged=True,all_prefixes=True,restore_prefix_maximum=True,dynamic_accessor_addresses=len(addresses),minimum_stack_guard=c.minimum_guard)
(ROOT/'build/deadline-optimization/cache-prefix.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
