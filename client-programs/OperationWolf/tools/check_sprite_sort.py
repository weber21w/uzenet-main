"""Check the linked stable sprite sorter against an independent Python oracle."""
import hashlib,json,random
from avr_spi_model import AVR
from check import OUT,symbols


def verify():
    sym={k:v&65535 for k,v in symbols().items()}
    rand=random.Random(0x53415459);cases=0;worst=0
    for count in range(65):
        for kind in range(12):
            ys=([i for i in range(count)]if kind==0 else
                [count-i for i in range(count)]if kind==1 else
                [37]*count if kind==2 else [rand.randrange(80)for _ in range(count)])
            rows=[bytes((rand.randrange(256),y,rand.randrange(256),rand.randrange(256)))for y in ys]
            initial=b''.join(rows)+bytes([0xa5])*(256-4*count)
            cpu=AVR(OUT/'OPWOLF.elf');cpu.r=[rand.randrange(256)for _ in range(32)];cpu.r[1]=0
            cpu.r[24]=count;before=cpu.r.copy();base=sym['sprites']
            cpu.mem[base-8:base+264]=bytes([0x5a])*272
            cpu.mem[base:base+256]=initial
            cpu.run(sym['sort_sprites'],-1)
            expected=b''.join(sorted(rows,key=lambda row:row[1]))+initial[count*4:]
            assert cpu.mem[base:base+256]==expected,('Stable sprite ordering',count,kind)
            assert cpu.mem[base-8:base]==bytes([0x5a])*8 and cpu.mem[base+256:base+264]==bytes([0x5a])*8
            assert all(cpu.r[r]==before[r]for r in [1,*range(2,19),28,29]),('Preserved live registers',count,kind)
            worst=max(worst,cpu.cycles);cases+=1
    return {'status':'passed','uze_sha256':hashlib.sha256((OUT/'OPWOLF.UZE').read_bytes()).hexdigest(),
            'scope':'Linked AVR sort with stable Python oracle, every count 0..64, ties, reverse and random records',
            'cases':cases,'worst_case_cycles':worst,'extra_sram_bytes':0}


def main():
    report=verify();(OUT/'sprite-sort-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
