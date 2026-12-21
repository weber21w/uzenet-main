"""Execute the real archive/lookup helpers at both directory capacity limits."""
import json,subprocess,tempfile,unittest
from pathlib import Path
from unittest.mock import patch
from test_asset_io import function
from uze_bundle import indexed_archive,asset_key,INDEXED_LIMIT
ROOT=Path(__file__).resolve().parents[1]

class AssetIndex(unittest.TestCase):
    def test_real_directory_and_lookup_helpers_with_fragmented_clusters(self):
        source=(ROOT/'combat.c').read_text().split('#define ARCHIVE_INDEX',1)[1]
        functions='\n'.join(function(source,sig) for sig in ('static u32 AssetKey(', 'static u8 ArchiveIndex('))
        a=source.index('static u8 VisibleOpen(const char *name,u8 music){');b=source.index('\n}\n',a)+3
        functions+=source[a:b]
        harness=r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;typedef unsigned UINT;
#define FR_OK 0
#define FA_OPENED 1
#define PSTR(s) (s)
#define memcmp_P memcmp
#define CHAIN_ROOT 0xf00
#define ARCHIVE_INDEX 0xa00
#if CHAIN_IMAGE
#define ARCHIVE_SLOT 12
#define ARCHIVE_LIMIT 104
#else
#define ARCHIVE_SLOT 20
#define ARCHIVE_LIMIT 64
#endif
struct {u8 tiles[53][32];u8 guard[16];} scratch;
#define pixels scratch.tiles
static u8 ram[65536],directory[12+104*16],archive_count;
static unsigned pos;static u32 cluster_step;
static struct {u32 org_clust,fsize,fptr;u8 flag,csize;} fs;
static u32 DiskWord(const void *p){const u8 *b=p;return b[0]|(u32)b[1]<<8|(u32)b[2]<<16|(u32)b[3]<<24;}
static void SpiRamWriteFrom(u8 bank,u16 at,const void *p,u16 n){assert(bank==1);memcpy(ram+at,p,n);}
static void SpiRamWriteU32(u8 bank,u16 at,u32 n){assert(bank==1);for(u8 i=0;i<4;++i)ram[at+i]=n>>(i*8);}
static void SpiRamReadInto(u8 bank,u16 at,void *p,u16 n){assert(bank==1);memcpy(p,ram+at,n);}
static u8 OpenArchive(void){fs.org_clust=2;fs.fsize=(u32)(ARCHIVE_LIMIT+1)*65536;fs.csize=4;return 1;}
static u8 SeekAsset(u32 at){assert(at==61952);pos=0;return 1;}
static int pf_read(void *p,u16 n,UINT *got){assert(pos+n<=sizeof directory);memcpy(p,directory+pos,n);pos+=n;*got=n;return 0;}
static u32 NextCluster(u32 n){return n+cluster_step;}
static void put(u8 *at,u32 n){for(u8 i=0;i<4;++i)at[i]=n>>(i*8);}
'''
        checks=r'''
int main(void){
    for(unsigned stride=1;stride<=3;stride+=2){
        cluster_step=stride;memset(directory,0,sizeof directory);memcpy(directory,"UZFILES2",8);directory[8]=ARCHIVE_LIMIT;
        memset(ram,0xa5,sizeof ram);memset(scratch.guard,0xa5,sizeof scratch.guard);
        for(unsigned i=0;i<ARCHIVE_LIMIT;++i){char name[13];snprintf(name,sizeof name,"N%07u.DAT",i);memcpy(directory+12+i*16,name,12);put(directory+24+i*16,61952-i);}
        assert(ArchiveIndex() && archive_count==ARCHIVE_LIMIT);
        for(unsigned i=0;i<ARCHIVE_LIMIT;++i){char name[13];snprintf(name,sizeof name,"N%07u.DAT",i);assert(VisibleOpen(name,1));assert(fs.fsize==61952-i && fs.org_clust==2+(i+1)*32*stride && !fs.fptr && fs.flag==FA_OPENED);}
        assert(!VisibleOpen("MISSING.DAT",0));assert(!VisibleOpen("n0000000.DAT",0));
        for(unsigned i=0;i<16;++i)assert(scratch.guard[i]==0xa5);
        for(unsigned i=0;i<12;++i)assert(ram[0xf04+i]==0xa5);
        for(unsigned i=0;i<ARCHIVE_LIMIT;++i){char name[13];snprintf(name,sizeof name,"N%07u.DAT",i);printf("%s %u\n",name,AssetKey(name));}
        directory[8]=ARCHIVE_LIMIT+1;assert(!ArchiveIndex());directory[8]=0;assert(!ArchiveIndex());
    }
    return 0;
}
'''
        with tempfile.TemporaryDirectory() as tmp:
            p=Path(tmp);(p/'index.c').write_text(harness+functions+checks)
            for chained in (0,1):
                subprocess.run(['gcc','-std=c99','-O2','-Wall','-Wextra','-Werror','-Wno-unused-parameter',f'-DCHAIN_IMAGE={chained}',str(p/'index.c'),'-o',str(p/'index')],check=True)
                lines=subprocess.check_output([str(p/'index')],text=True).splitlines()
                for row in lines:
                    name,key=row.split();self.assertEqual(asset_key(name),int(key))

    def test_packaging_accepts_104_entries_and_rejects_overflow_and_collisions(self):
        with tempfile.TemporaryDirectory() as tmp:
            paths=[]
            for i in range(INDEXED_LIMIT+1):
                p=Path(tmp)/f'N{i:07}.DAT';p.write_bytes(b'x');paths.append(p)
            raw,entries=indexed_archive(paths[:INDEXED_LIMIT]);self.assertEqual(len(entries),104)
            with self.assertRaises(ValueError):indexed_archive(paths)
            with self.assertRaises(ValueError):indexed_archive(paths[:1]*2)
            with patch('uze_bundle.asset_key',return_value=123):
                with self.assertRaises(ValueError):indexed_archive(paths[:2])
            self.assertLessEqual(61964+len(entries)*16,65536)
if __name__=='__main__':unittest.main(verbosity=2)
