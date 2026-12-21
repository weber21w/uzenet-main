"""Exercise real-cartridge dictionary chains, wraparound and interrupted probes."""
import argparse,hashlib,json,struct
from pathlib import Path
from emulator_calls import Calls,ROOT
from full_color_word_checks import check_find_interrupts


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--game',type=Path,default=ROOT/'build/full-color-256k/game')
    parser.add_argument('--out',type=Path,default=ROOT/'build/full-color-256k/find-probe-check')
    args=parser.parse_args();args.out.mkdir(parents=True,exist_ok=True)
    image=(args.game/'GAUNT256.UZE').read_bytes();base=209920+16176;samples=[]
    with Calls(args.game,args.out/'emulator',spiram_pages_mode=4,rom_name='GAUNT256.UZE') as c:
        c.api.commands(['WRITE_MEM IO 95 0','WRITE_MEM IO 129 0','WRITE_MEM IO 76 80','WRITE_MEM IO 77 1'])
        assert c.call('SpiRamInitGetSize')[0]==4
        for key in (0,0x1234,0xfef0,0xff00):
            start=((key*40503)&65535)>>5;step=((key&255)^(key>>8))|1|((key>>8)&7)<<8
            slots=[(start+n*step)%2048 for n in range(2048)]
            assert len(set(slots))==2048
            for collisions in (0,1,2,17,2047,2048):
                generation=240 if key&256 else 16
                table=bytearray(struct.pack('<HBB',1 if key==0 else 0,6,0x39)*2048)
                if collisions<2048:
                    slot=slots[collisions]
                    struct.pack_into('<HBB',table,slot*4,key,generation|13,0xa8)
                    expected=[slot&255,slot>>8,13,0xa8]
                else:expected=[255,255,255,0]
                c.write('SPIRAM',base,table)
                _,cycles=c.call('FullColorWordFind',[(24,key,2),(22,generation,1)])
                assert c.api.command('READ_REGS')['regs'][22:26]==expected,(key,collisions,expected)
                assert not c.api.memory('IO',77,1)[0]&64,'SPI write collision'
                samples.append(dict(key=key,collisions=collisions,kind='hit' if collisions<2048 else 'full',cycles=cycles))
            # Empty or stale slots terminate a chain, including a stale key match.
            for tag in (255,0x16,0xe6):
                generation=240
                table=bytearray(struct.pack('<HBB',1 if key==0 else 0,6,0x39)*2048)
                slot=slots[17];struct.pack_into('<HBB',table,slot*4,key,tag,0xa8)
                c.write('SPIRAM',base,table)
                _,cycles=c.call('FullColorWordFind',[(24,key,2),(22,generation,1)])
                assert c.api.command('READ_REGS')['regs'][22:26]==[slot&255,slot>>8,255,0],(key,tag)
                assert c.api.memory('SPIRAM',base,8192)==table,'Lookup changed dictionary'
                samples.append(dict(key=key,collisions=17,kind=f'missing-{tag}',cycles=cycles))
        # Interrupt the first probe, then require the preserved stride to find
        # a current-generation entry after seven collisions and slot wrap.
        key=0xfef0;start=((key*40503)&65535)>>5;step=0x60f
        table=bytearray(b'\0\0\6\x39'*2048);slot=(start+7*step)%2048
        struct.pack_into('<HBB',table,slot*4,key,0xfd,0xa8);c.write('SPIRAM',base,table)
        interrupted=check_find_interrupts(c,table,lookup=(key,slot,13,0xa8),generation=240)
        assert c.api.memory('SPIRAM',base,8192)==table
        report=dict(passed=True,cartridge_sha256=hashlib.sha256(image).hexdigest(),cases=len(samples),
                    samples=samples,interrupts=interrupted,minimum_stack_guard=c.minimum_guard)
    (args.out/'result.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k not in ('samples','interrupts')},indent=2))


if __name__=='__main__':main()
