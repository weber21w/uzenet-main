"""Force actual HSYNC IRQs during SPI receive and partial return-frame unwind."""
import hashlib,json
from emulator_calls import Calls,ROOT
from full_color_word_checks import check_find_interrupts

GAME=ROOT/'build/full-color-256k/game'
OUT=ROOT/'build/full-color-256k/find-irq-check'


def main():
    OUT.mkdir(parents=True,exist_ok=True)
    image=(GAME/'GAUNT256.UZE').read_bytes();table=bytearray(b'\0\0\xff\0'*2048)
    key=0x1234;slot=((key*40503)&65535)>>5
    table[slot*4:slot*4+4]=bytes([0x34,0x12,6,0xa8])
    with Calls(GAME,OUT/'emulator',spiram_pages_mode=4,rom_name='GAUNT256.UZE') as c:
        c.api.commands(['WRITE_MEM IO 95 0','WRITE_MEM IO 129 0'])
        startup_io=list(c.api.memory('IO',76,2))
        c.api.commands(['WRITE_MEM IO 76 80','WRITE_MEM IO 77 1'])
        assert c.call('SpiRamInitGetSize')[0]==4
        c.write('SPIRAM',209920+16176,table)
        samples=check_find_interrupts(c,table)
        expected=8 if 'fc_word_find_restore_yh' in c.sym else 3
        assert len(samples)==expected,'Expected receive clocks and all available return-frame boundaries'
        report=dict(passed=True,cartridge_sha256=hashlib.sha256(image).hexdigest(),startup_spi_io=startup_io,interrupts=samples,minimum_stack_guard=c.minimum_guard)
    (OUT/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

if __name__=='__main__':main()
