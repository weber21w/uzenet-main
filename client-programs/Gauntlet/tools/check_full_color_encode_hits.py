"""Check real-cartridge hit results, context/dictionary preservation and ABI.

Static and current-generation entries must resolve even when allocation is
exhausted; distinct saved registers expose ABI mistakes in the fast return.
"""
import argparse,hashlib,json,struct
from pathlib import Path
from emulator_calls import Calls,ROOT


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--game',type=Path,default=ROOT/'build/full-color-256k/game')
    parser.add_argument('--out',type=Path,default=ROOT/'build/full-color-256k/encode-hit-check')
    args=parser.parse_args();args.out.mkdir(parents=True,exist_ok=True)
    image=(args.game/'GAUNT256.UZE').read_bytes();base=209920+16176
    samples=[]
    with Calls(args.game,args.out/'emulator',spiram_pages_mode=4,rom_name='GAUNT256.UZE') as c:
        c.api.commands(['WRITE_MEM IO 95 0','WRITE_MEM IO 129 0'])
        assert c.call('SpiRamInitGetSize')[0]==4
        context=c.sym['hero_background']&4095
        for generation in (16,240):
            table=bytearray(b'\0\0\xff\0'*2048);entries=[]
            for n in range(32):
                key=(n*673+139)&65535;slot=((key*40503)&65535)>>5
                assert table[slot*4+2]==255
                page=(1,2,3,4,6,7,8,9,10,11,12,13)[n%12];code=(n*47)%253
                tag=generation if n&1 else 0
                struct.pack_into('<HBB',table,slot*4,key,page|tag,code);entries.append((key,page,code))
            c.write('SPIRAM',base,table)
            # Preserve all dynamic state even for a hit at full capacity.
            for full in (False,True):
                state=struct.pack('<HHHHHBBBBH',503,223,512 if full else 17,0xabcd,256 if full else 133,4,12 if full else 7,49,generation,1837)
                for n,(key,page,code) in enumerate(entries):
                    c.write('SRAM',context,state)
                    for start in (2,8,14,28):
                        c.api.commands([f'WRITE_REG R{r} {(r*73+n*17+generation)&255}' for r in range(start,min(start+6,18) if start<28 else 30)])
                    _,cycles=c.call('FullColorWordEncode',[(24,context,2),(22,key,2)])
                    assert c.api.command('READ_REGS')['regs'][22:26]==[code,page,0,0],('Hit result',generation,full,n)
                    assert c.api.memory('SRAM',context,16)==state,('Hit changed context',generation,full,n)
                    samples.append(dict(generation=generation,full=full,key=key,cycles=cycles))
            assert c.api.memory('SPIRAM',base,8192)==table,'Hit changed dictionary'
        guard=c.minimum_guard
    report=dict(passed=True,cartridge_sha256=hashlib.sha256(image).hexdigest(),cases=len(samples),minimum_stack_guard=guard,samples=samples)
    (args.out/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

if __name__=='__main__':main()
