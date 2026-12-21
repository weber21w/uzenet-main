"""CD subsections from MKBONUS.C/MKMAIN.C, checked against retail MK3."""
import hashlib
import struct
from source_moves import EXE_SHA256

WINNER_TABLE=0x80094ff4
NATIVE_FIGHTERS={19:0,20:4,21:1,23:13,24:7,22:8,25:5,70:14}


def cd_segments(executable):
    assert hashlib.sha256(executable).hexdigest()==EXE_SHA256
    def words(address,count=1,kind='I'):
        return struct.unpack_from('<'+str(count)+kind,executable,address-0x80010000+2048)
    waits=words(WINNER_TABLE,15,'H')
    assert waits==(2252,9752,1502,5252,11252,10502,8252,6002,752,3002,2,7502,6752,3752,9002)
    assert words(0x8003d838)[0]==0x3404001e  # a0=30: wins + flawless
    assert words(0x8003d890)[0]==0x3404001f  # a0=31: plain wins
    # start_tune: a2=1100, a3=2500; the loop seek is 450 sectors.
    assert words(0x80023554)[0]==0x3406044c
    assert words(0x80023564)[0]==0x340709c4
    assert words(0x80023570)[0]==0x340201c2
    assert words(0x80023580)[0]==0x0c01f9ee
    # The beginning of fight tracks contains round/fight calls. Retain the
    # practical excerpt player, but repeat only the gameplay subsection.
    result={i:(track,1100,32) for i,track in enumerate((17,19,20))}
    result.update({9:(7,0,32),10:(4,0,20),65:(61,0,7)})  # 65: fight, moved for Stryker's wins
    # Track 30 bakes in "flawless". Track 31 is the ordinary wins bank;
    # flawless remains a separate WESS event controlled by round health.
    result.update({index:(31,waits[native],7) for index,native in NATIVE_FIGHTERS.items()})
    return result
