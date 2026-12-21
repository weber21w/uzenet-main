"""Execute the production SD helpers against fragmented FAT chains and I/O faults."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


def function(source, signature):
    start = source.index(signature)
    brace = source.index('{', start)
    depth = 1
    end = brace + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]


class AssetIo(unittest.TestCase):
    def test_production_helpers(self):
        source = (ROOT / 'combat.c').read_text()
        helpers = '\n'.join(function(source, sig) for sig in (
            'static u32 DiskWord(', 'static u32 NextCluster(',
            'static u8 TransferFile('))
        harness = r'''
#include <stdint.h>
#include <assert.h>
#include <string.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32;
typedef unsigned int UINT;
#define RES_OK 0
#define FR_OK 0
static struct {u8 fs_type;u32 fatbase,n_fatent;} fs;
static u8 pixels[52][32],fat[2048],input[5000],output[5000];
static u32 last_sector;static u16 last_offset,last_length;
static unsigned reads,writes,waits,music,pos;
static int disk_fail,read_fail,short_read;
static u8 expected_bank;
static u16 expected_base;
static int disk_readp(u8 *dst,u32 sector,u16 offset,u16 length){
    last_sector=sector;last_offset=offset;last_length=length;
    if(disk_fail)return 1;
    unsigned at=(sector-fs.fatbase)*512+offset;
    assert(at+length<=sizeof(fat));memcpy(dst,fat+at,length);return RES_OK;
}
static int pf_read(void *dst,u16 n,UINT *got){
    ++reads;if(read_fail && reads==2)return 1;
    if(short_read && reads==2)--n;
    assert(pos+n<=sizeof(input));memcpy(dst,input+pos,n);pos+=n;*got=n;return FR_OK;
}
static void SpiRamWriteFrom(u8 bank,u16 at,const void *data,u16 n){
    assert(bank==expected_bank);assert(at==expected_base+writes*sizeof(pixels));
    assert(at-expected_base+n<=sizeof(output));memcpy(output+at-expected_base,data,n);++writes;
}
static void ScrollWait(u8 enabled){assert(enabled==7);++waits;}
static void Music(void){++music;}
'''
        checks = r'''
static void reset_transfer(void){
    reads=writes=waits=music=pos=0;read_fail=short_read=0;
    memset(output,0xcc,sizeof(output));expected_bank=1;expected_base=1234;
}
static void put(unsigned at,u32 value){for(unsigned i=0;i<4;++i)fat[at+i]=value>>(i*8);}
int main(void){
    fs.fatbase=123;fs.n_fatent=1000;
    /* Deliberately noncontiguous chains cross FAT sector boundaries. */
    fs.fs_type=2;put(255*2,300);put(300*2,17);put(17*2,256);
    assert(NextCluster(255)==300 && last_sector==123 && last_offset==510 && last_length==2);
    assert(NextCluster(300)==17 && last_sector==124 && last_offset==88);
    assert(NextCluster(17)==256);
    memset(fat,0,sizeof(fat));fs.fs_type=3;
    put(127*4,0xa000012c);put(300*4,17);put(17*4,128);
    assert(NextCluster(127)==300 && last_sector==123 && last_offset==508 && last_length==4);
    assert(NextCluster(300)==17 && last_sector==125 && last_offset==176);
    assert(NextCluster(17)==128);
    /* EOF, free/reserved links, range errors and disk failures must stop. */
    for(unsigned kind=2;kind<=3;++kind){
        fs.fs_type=kind;unsigned at=10*(kind==3?4:2);
        u32 bad[]={0,1,1000,0xffff,0xfffffff};
        for(unsigned i=0;i<5;++i){put(at,bad[i]);assert(!NextCluster(10));}
        put(at,23);disk_fail=1;assert(!NextCluster(10));disk_fail=0;
    }
    for(unsigned i=0;i<sizeof(input);++i)input[i]=(i*37+19)&255;
    unsigned sizes[]={0,1,sizeof(pixels),sizeof(pixels)+1,4999};
    for(unsigned i=0;i<5;++i)for(unsigned visible=0;visible<2;++visible){
        reset_transfer();unsigned n=sizes[i],chunks=(n+sizeof(pixels)-1)/sizeof(pixels);
        assert(TransferFile(1,1234,n,visible,7));assert(reads==chunks && writes==chunks);
        assert(waits==(visible?chunks:0) && music==(visible?0:chunks));
        assert(!memcmp(input,output,n));if(n<sizeof(output))assert(output[n]==0xcc);
    }
    for(unsigned fault=0;fault<2;++fault){
        reset_transfer();if(fault)short_read=1;else read_fail=1;
        assert(!TransferFile(1,1234,4999,1,7));
        assert(reads==2 && writes==1 && waits==1 && !music);
        assert(!memcmp(input,output,sizeof(pixels)) && output[sizeof(pixels)]==0xcc);
    }
    return 0;
}
'''
        compiler = shutil.which('gcc') or ('C:/mingw32/bin/gcc.exe' if os.name == 'nt' else None)
        self.assertTrue(compiler, 'A host C compiler is required')
        with tempfile.TemporaryDirectory(prefix='ladx-asset-io-') as tmp:
            src = Path(tmp) / 'test.c'
            exe = Path(tmp) / ('test.exe' if os.name == 'nt' else 'test')
            src.write_text(harness + helpers + checks)
            # Host int/size_t are wider than AVR's 16-bit arithmetic.
            subprocess.run([compiler, '-std=c99', '-O2', '-Wall', '-Wextra', '-Werror', '-Wno-sign-compare', str(src), '-o', str(exe)], check=True)
            subprocess.run([str(exe)], check=True)


if __name__ == '__main__':
    unittest.main()
