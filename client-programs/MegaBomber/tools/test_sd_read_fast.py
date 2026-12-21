#!/usr/bin/env python3
"""Exercise the actual fast reader with a host SPI register model (requires g++).

This verifies byte order, addressing, CRC rejection and retry behavior, not
electrical timing. AVR builds separately verify the real avr-libc CRC code.
"""
from pathlib import Path
import subprocess
import tempfile

R = Path(__file__).resolve().parents[1]
reader = (R/'kernel/sd_read_fast.c').read_text()
reader = reader.replace('#include <avr/io.h>', '').replace('#include <util/crc16.h>', '')
harness = r'''
#include <cstdint>
#include <cassert>
#include <cstring>
#include <vector>
#include <cstdio>
#define MAP 0
#define SPIF 7
#define _BV(n) (1U << (n))
static const uint8_t SPSR=0x80;
static std::vector<uint8_t> wire;
static size_t pos;
static uint8_t incoming;
static unsigned attempts,releases;
static uint32_t command_arg;
static unsigned mode;
static uint8_t payload[512];
struct SpiData {
    void operator=(uint8_t v){
        assert(v==0xff);
        assert(pos<wire.size());
        incoming=wire[pos++];
    }
    operator uint8_t() const { return incoming; }
} SPDR;
// Independent bit-at-a-time reference generates the card's CRC.
static uint16_t reference(uint16_t crc,uint8_t value){
    crc^=(uint16_t)value<<8;
    for(unsigned i=0;i<8;i++) crc=(crc&0x8000)?(crc<<1)^0x1021:crc<<1;
    return crc;
}
// Host equivalent of avr-libc's algebraic XMODEM update.
static uint16_t _crc_xmodem_update(uint16_t crc,uint8_t value){
    uint8_t x=(crc>>8)^value;
    x^=x>>4;
    return (crc<<8)^((uint16_t)x<<12)^((uint16_t)x<<5)^x;
}
uint8_t MBSD_Command(uint8_t cmd,uint32_t arg){
    assert(cmd==17); attempts++; command_arg=arg; wire.clear(); pos=0;
    if(mode==1) return 1;
    if(mode==2){ wire.assign(4096,0xff); return 0; }
    if(mode==3){ wire.push_back(0xfd); return 0; }
    wire.push_back(0xff); wire.push_back(0xff); wire.push_back(0xfe);
    uint16_t crc=0;
    for(uint8_t v:payload){ wire.push_back(v); crc=reference(crc,v); }
    if(mode==4 || (mode==5 && attempts==1)) crc^=1;
    wire.push_back(crc>>8); wire.push_back(crc&255);
    return 0;
}
void MBSD_Release(){ releases++; }
'''
checks = r'''
int main(){
    // Cover every high CRC byte / data-byte pair and several low CRC bytes.
    for(unsigned hi=0;hi<256;hi++) for(unsigned value=0;value<256;value++)
        for(unsigned lo:{0U,1U,127U,255U}){
            uint16_t crc=(hi<<8)|lo;
            assert(_crc_xmodem_update(crc,value)==reference(crc,value));
        }
    uint8_t guarded[514];
    mb_sdc_t fs={}; fs.bufp=guarded+1; fs.flags=3; fs.csize=64;
    fs.cclus=12345; fs.datap=2048; fs.csec=63;
    for(unsigned pattern=0;pattern<4;pattern++){
        for(unsigned i=0;i<512;i++) payload[i]=pattern==0?0:pattern==1?255:pattern==2?i:(i*73+i/7);
        for(unsigned flags:{1U,3U,9U,11U}){
            fs.flags=flags; mode=0; attempts=releases=0; memset(guarded,0xa5,sizeof guarded);
            mb_sdc_t before=fs;
            assert(MbSdReadSectorFast(&fs)==0);
            uint32_t sector=(flags&8)?fs.cclus:(fs.cclus-2)*fs.csize+fs.datap+fs.csec;
            assert(command_arg==((flags&2)?sector:sector<<9));
            assert(attempts==1 && releases==1 && pos==wire.size());
            assert(memcmp(guarded+1,payload,512)==0);
            assert(guarded[0]==0xa5 && guarded[513]==0xa5);
            assert(memcmp(&before,&fs,sizeof fs)==0);
        }
    }
    fs.flags=3;
    for(mode=1;mode<=5;mode++){
        attempts=releases=0;
        uint8_t result=MbSdReadSectorFast(&fs);
        assert(result==(mode==1?2:mode==2 || mode==3?3:mode==4?4:0));
        assert(attempts==2 && releases==2);
        if(mode==5) assert(memcmp(guarded+1,payload,512)==0);
    }
    fs.flags=0; attempts=releases=0;
    assert(MbSdReadSectorFast(&fs)==1 && attempts==0 && releases==0);
    puts("PASS: fast SD reader exact sector copy, SDHC/SDSC/FAT16-root addressing, CRC, bounded token timeout, retry and buffer guards");
}
'''
with tempfile.TemporaryDirectory(prefix='mb-sd-reader-') as temp:
    source=Path(temp)/'test.cpp'
    binary=Path(temp)/'test'
    source.write_text(harness+'\n'+reader+'\n'+checks)
    subprocess.run(['g++','-std=c++11','-O2','-Wall','-Wextra','-Werror',
                    '-I',str(R/'kernel'),str(source),'-o',str(binary)],check=True)
    subprocess.run([str(binary)],check=True)
