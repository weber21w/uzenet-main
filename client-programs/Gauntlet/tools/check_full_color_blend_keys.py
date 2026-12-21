"""Real-game packet/alpha oracle for all four/five-group masks and parities.

Preseed exact merged words so normal cases exercise real dictionary hits,
including exhausted allocation contexts. Failure cases check partial commits.
"""
import argparse,hashlib,json,struct
from pathlib import Path
from emulator_calls import Calls,ROOT

PAGES=(1,2,3,4,6)
BASE=209920+16176


def dictionary(entries):
    table=bytearray(b'\0\0\xff\0'*2048);slots={}
    for key,(page,code) in entries.items():
        slot=((key*40503)&65535)>>5
        step=((key&255)^(key>>8))|1;step+=(key>>8&7)<<8
        while table[slot*4+2]!=255:slot=(slot+step)&2047
        struct.pack_into('<HBB',table,slot*4,key,page,code);slots[key]=slot
    return table,slots


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--game',type=Path,default=ROOT/'build/full-color-256k/game')
    parser.add_argument('--out',type=Path,default=ROOT/'build/full-color-256k/blend-key-check')
    args=parser.parse_args();args.out.mkdir(parents=True,exist_ok=True)
    image=(args.game/'GAUNT256.UZE').read_bytes();samples=[];failures=[]
    with Calls(args.game,args.out/'emulator',spiram_pages_mode=4,rom_name='GAUNT256.UZE') as c:
        c.api.commands(['WRITE_MEM IO 95 0','WRITE_MEM IO 129 0'])
        assert c.call('SpiRamInitGetSize')[0]==4
        def flash(name):return image[512+c.sym[name]:512+c.sym[name]+16]
        palette=flash('fc_word_room_palette');alpha=flash('fc_word_alpha_index')
        context=c.sym['hero_background']&4095
        background={page:bytes((n*3+page*5+(n>>2))&15 for n in range(256)) for page in PAGES[:4]}
        for page,indices in background.items():c.write('SRAM',page*256,bytes(palette[n] for n in indices))
        initial=bytes((0x12,4,8,0x34,12,16,0x12,20,24))
        oldwords=[]
        for cell in range(3):
            for half in range(2):
                page=(initial[cell*3]>>(4 if half==0 else 0))&15;code=initial[cell*3+1+half]
                oldwords.append(list(background[page][code:code+4]))
        def packet_reference(head,selected,entries,merged):
            expected=bytearray(initial);pixels=sum(oldwords,[])
            for group in selected:
                absolute=head+group;cell,half=divmod(absolute,2);page,code=entries[merged[group]]
                expected[cell*3]=(expected[cell*3]&(15 if half==0 else 240))|(page<<(4 if half==0 else 0))
                expected[cell*3+1+half]=code
                pixels[absolute*4:absolute*4+4]=[(merged[group]>>shift)&15 for shift in (12,8,4,0)]
            return bytes(expected),bytes(palette[n] for n in pixels)
        def prepare(keys,used=512):
            c.write('SRAM',context,struct.pack('<HHHHHBBBBH',0,0,used,0xabcd,256,4,12,49,16,1837))
            c.write('SRAM',0x58f,b'\xa5'+initial+b'\x5a')
            c.write('SRAM',0x59f,b'\xa5'+struct.pack('<5H',*keys)+b'\x5a')
            for start in (2,8,14,28):
                c.api.commands([f'WRITE_REG R{r} {(r*71+len(samples)*19)&255}' for r in range(start,min(start+6,18) if start<28 else 30)])
        def verify(expected,pixels,keys,label):
            assert c.api.memory('SRAM',0x58f,11)==b'\xa5'+expected+b'\x5a',('Packet bytes/bounds',label)
            assert c.api.memory('SRAM',0x59f,12)==b'\xa5'+struct.pack('<5H',*keys)+b'\x5a',('Keys/bounds',label)
            decoded=bytearray()
            for cell in range(3):
                for half in range(2):
                    page=(expected[cell*3]>>(4 if half==0 else 0))&15;code=expected[cell*3+1+half]
                    decoded.extend(c.api.memory('SRAM',page*256+code,4))
            assert decoded==pixels,('Independent alpha pixels',label)
        for head in range(2):
            for count in (4,5):
                for pattern in range(4):
                    sources=[];keys=[];merged=[];entries={};lut=bytearray(256)
                    for group in range(5):
                        source=[1+(group*3+n*5)%15 for n in range(4)]
                        if pattern==1:source=[v if (group+n)%3==0 else 0 for n,v in enumerate(source)]
                        if pattern==2:source=[0]*4
                        if pattern==3:source=[1]*4
                        sources.append(source);keys.append(sum(v<<shift for v,shift in zip(source,(12,8,4,0))))
                        if group>=count:continue
                        values=[alpha[v] if v else oldwords[head+group][n] for n,v in enumerate(source)]
                        key=sum(v<<shift for v,shift in zip(values,(12,8,4,0)));merged.append(key)
                        if key not in entries:
                            code=len(entries)*4;entries[key]=(6,code);lut[code:code+4]=bytes(palette[v] for v in values)
                    table,slots=dictionary(entries);c.write('SPIRAM',BASE,table);c.write('SRAM',6*256,lut)
                    for mask in range(1<<count):
                        prepare(keys);before=c.api.memory('SRAM',context,16)
                        status,cycles=c.call('FullColorWordBlendKeys',[(24,context,2),(22,mask,1),(20,head,1),(18,count,1)])
                        assert status==0,('Blend status',head,count,pattern,mask)
                        expected,pixels=packet_reference(head,[g for g in range(count) if mask>>g&1],entries,merged)
                        verify(expected,pixels,keys,(head,count,pattern,mask))
                        assert c.api.memory('SRAM',context,16)==before,'Hit changed context'
                        samples.append(dict(head=head,count=count,pattern=pattern,mask=mask,cycles=cycles))
                    assert c.api.memory('SPIRAM',BASE,8192)==table,'Blend hit changed dictionary'
                    if pattern==0 and len(set(merged))==count:
                        for failed in range(count):
                            missing=bytearray(table);missing[slots[merged[failed]]*4+2]=255
                            c.write('SPIRAM',BASE,missing)
                            for used,status_expected in ((0,1),(512,2)):
                                prepare(keys,used)
                                status,cycles=c.call('FullColorWordBlendKeys',[(24,context,2),(22,(1<<count)-1,1),(20,head,1),(18,count,1)])
                                assert status==status_expected,('Blend failure status',head,count,failed,used,status)
                                expected,pixels=packet_reference(head,range(failed),entries,merged)
                                verify(expected,pixels,keys,('failure',head,count,failed,used))
                                assert c.api.memory('SPIRAM',BASE,8192)==missing,'Failure changed dictionary'
                                failures.append(dict(head=head,count=count,failed=failed,status=status,cycles=cycles))
        guard=c.minimum_guard
    report=dict(passed=True,cartridge_sha256=hashlib.sha256(image).hexdigest(),cases=len(samples),failures=len(failures),
                minimum_stack_guard=guard,samples=samples,failure_samples=failures)
    (args.out/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ('samples','failure_samples')},indent=2))

if __name__=='__main__':main()
