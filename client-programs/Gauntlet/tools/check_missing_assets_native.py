"""Real SPI copies, cold tables and revealed-object construction on AVR."""
import json,re,struct,random
from emulator_calls import Calls,ROOT
from missing_gameplay_fixture import build
from export_special_art import DESTINATION,data
from sfx_storage import streams,SPI,SPECIAL_CUES,GUI_CUES

def main():
    folder=ROOT/'build/missing-gameplay';report={'passed':False}
    pack=(ROOT/'default/LEVEL1.DAT').read_bytes()
    with Calls(build(),folder/'cold-native',resident_bootloader=False) as c:
        c.call('SpiRamInitGetSize');c.api.command('WRITE_MEM IO 95 0')
        c.put('s240_enabled',0);c.put('s240_busy',1)
        c.write('SPIRAM',0,pack)
        values=list(map(int,re.search(r'initial\[128\].*?=\{([^}]+)',(ROOT/'monsters.c').read_text())[1].split(',')))
        for i,v in enumerate(values):assert c.call('Initial',[(24,i,1)])[0]==v,(i,v)
        for cue,stream in streams().items():
            if cue not in SPI or cue==0x16 or cue in SPECIAL_CUES or cue in GUI_CUES:continue
            assert pack[SPI[cue][1]:SPI[cue][1]+len(stream)]==stream,('asset overlap',cue)
        c.write('SPIRAM',DESTINATION,data())
        cpu=(ROOT/'build/levels/099.cpu').read_bytes()
        for kind in range(256):
            p=cpu[0xbbdc+kind] if kind<76 else 0
            expected=((p>>1)&1)|((p>>2)&2)|((p>>5)&4)
            assert c.call('ShotFlags',[(24,kind,1)])[0]==expected,kind
        rng=random.Random(101)
        for source,dest,n in ((64000,110000,2137),(70000,65000,1600),(16000,40000,0),(16384,90000,1),(65000,110000,512),(20000,100000,7700)):
            blob=rng.randbytes(n);c.write('SPIRAM',source,blob);c.write('SPIRAM',dest,b'\xa5'*(n+1))
            c.call('SpiCopy',[(22,source,4),(18,dest,4),(16,n,2)])
            assert c.api.memory('SPIRAM',dest,n+1)==blob+b'\xa5',(source,dest,n)
        c.write('SPIRAM',0,pack)
        c.write('SPIRAM',97088,bytes(2048));c.write('SPIRAM',11824,bytes((0,255,255,255,255,255,255,255)))
        c.put('cached_x',255);c.put('cached_y',255);c.put('sprite_count',0);c.put('player_count',1)
        for kind in (3,10,11,12,18,23,25,26,28,35,45,49,54,59,62,63,70,71,75):
            slot=12;x=20;y=20
            c.write('SPIRAM',97088+0x400+slot,bytes((kind,)));c.write('SPIRAM',97088+0x480+slot,bytes((x*4,)))
            c.write('SPIRAM',97088+0x500+slot,bytes((y*4,)));c.write('SPIRAM',97088+0x600+slot,b'\x07')
            c.write('SPIRAM',15808+slot,bytes((kind,)));c.write('SPIRAM',96064+slot*8,bytes(8))
            c.call('NesCache',[(24,1,1)])
            c.call('PlaceContents',[(24,slot,1),(22,kind,1),(20,3,1),(18,1,1)])
            live=kind==3 or 18<=kind<=26 or 28<=kind<=45
            floor=10<=kind<=12 or 54<=kind<=59 or kind in (62,63,71)
            for dy in range(2):
                at=(y+dy)*64+x
                assert c.api.memory('SPIRAM',88384+at,2)==bytes((int(not live and not floor),))*2,('blocked',kind)
                assert c.api.memory('SPIRAM',11840+at,2)==bytes((0 if live else slot+1,))*2,('interaction',kind)
            if live:
                expected=struct.pack('<6BH',x,y,kind,8 if kind==25 else 0,3,int(kind!=26),7)
                assert c.api.memory('SPIRAM',96064+slot*8,8)==expected,('actor',kind)
            if kind in (25,75):assert slot in c.api.memory('SPIRAM',11825,7)
        report.update(passed=True,initial_table=128,shot_properties=256,copies=6,constructors=19,minimum_stack_guard=c.minimum_guard)
    (folder/'cold-native.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
if __name__=='__main__':main()
