"""Compile the six native SFX through their actual driver release frames."""
import json
import hashlib
from build import ROOT,BUILD
from compile_music import Driver
from trace_audio import ROM_SHA256

EFFECTS=[('demo_sfx',0x90),('hurt_sfx',0x91),('kill_sfx',0xa0),
         ('block_sfx',0x98),('pickup_sfx',0x96),('death_sfx',0x9a)]


def compile_effects(rom):
    assert hashlib.sha256(rom).hexdigest()==ROM_SHA256
    text='';report=[]
    for name,command in EFFECTS:
        driver=Driver(rom,command);records=[];previous=0
        for frame in range(180):
            writes=driver.step()
            owned=sum(1<<i for i in range(4) if driver.m.memory[0xde40+i*48]&4)
            # Preserve ownership through the release write, including silence.
            records.append((owned|previous,bytes(writes)));previous=owned
            if not any(driver.m.memory[a]&128 for a in (0xdf00,0xdf30,0xdf60)):
                assert frame and driver.m.memory[0xde11]==0
                break
        else:raise AssertionError(('Effect did not release',command))
        priority=rom[0x18ad5+(command&127)-1]&127
        packed=bytearray();i=0
        while i<len(records):
            mask,writes=records[i]
            if not writes:
                n=1
                while n<128 and i+n<len(records) and records[i+n]==(mask,b''):n+=1
                packed.extend((127+n,mask));i+=n
            else:
                assert len(writes)<128
                packed.extend((len(writes),mask));packed.extend(writes);i+=1
        assert len(packed)<256
        text+=f'static const uint8_t {name}[] PROGMEM={{'+','.join(map(str,packed))+'};\n'
        text+=f'#define {name.upper()}_PRIORITY {priority}u\n'
        # Independent raw-driver oracle: uncompressed records and ownership.
        reference=bytes((command,priority,len(records)))+b''.join(bytes((mask,len(writes)))+writes for mask,writes in records)
        (BUILD/f'effect_reference_{command:02x}.psg').write_bytes(reference)
        report.append(dict(command=command,priority=priority,frames=len(records),bytes=len(packed)))
    (BUILD/'demo_audio.h').write_text(text,encoding='ascii')
    (BUILD/'effects.json').write_text(json.dumps(report,indent=2)+'\n')
    print('Effects: driver priorities, channel ownership and natural release frames verified')


if __name__=='__main__':
    compile_effects((ROOT/'assets/Golden Axe Warrior (1991)(Sega).bin').read_bytes())
