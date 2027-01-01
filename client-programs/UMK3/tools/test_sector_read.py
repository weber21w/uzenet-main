"""Sector-bounded Petit FAT C versus the original general read function."""
import ctypes,itertools,os,subprocess,tempfile,unittest
from pathlib import Path
from source_disk_read import read_function,sector_read

ROOT=Path(__file__).resolve().parents[1]
def harness(text):
    original=read_function(text);bounded,_=sector_read(text)
    return '''#include <stdint.h>
#include <string.h>
#include <assert.h>
typedef uint8_t BYTE,DRESULT;
typedef uint16_t UINT;
typedef uint32_t DWORD,CLUST;
typedef enum {FR_OK,FR_DISK_ERR,FR_NOT_READY,FR_NO_FILE,FR_NOT_OPENED,FR_NOT_ENABLED} FRESULT;
typedef struct {BYTE flag,csize;DWORD fptr,fsize,org_clust,curr_clust,dsect;} FATFS;
#define PF_USE_READ 1
#define FA_OPENED 1
#define ABORT(err) {fs->flag=0;return err;}
static FATFS state,*FatFs;
static BYTE fault;
static DWORD reads,fats,sectors,trace;
static void record(DWORD v){trace=(trace^v)*UINT32_C(16777619);}
static CLUST get_fat(CLUST cluster){fats++;record(cluster);return fault==2?0:(cluster*13+7)%65521+2;}
static DWORD clust2sect(CLUST cluster){sectors++;record(cluster);return fault==3?0:768+(cluster-2)*state.csize;}
static DRESULT disk_readp(BYTE *dst,DWORD sector,UINT offset,UINT n){
    assert(offset+n<=512);reads++;record(sector);record(offset);record(n);
    if(fault==1)return 1;
    for(UINT i=0;i<n;i++){BYTE value=(BYTE)(sector^(sector>>8)^(offset+i));if(dst)dst[i]=value;record(value);}
    return 0;
}
'''+original+'\n'+bounded+'''
void exercise(BYTE which,DWORD pointer,DWORD size,BYTE cluster_size,BYTE flags,UINT count,
              BYTE failure,BYTE disabled,BYTE stream,DWORD *out,BYTE *buffer){
    memset(&state,0,sizeof state);state.fptr=pointer;state.fsize=size;state.csize=cluster_size;
    state.flag=flags;state.org_clust=17;state.curr_clust=29;state.dsect=733;
    FatFs=disabled?0:&state;fault=failure;reads=fats=sectors=0;trace=UINT32_C(2166136261);
    memset(buffer,165,544);UINT got=65535;
    FRESULT result=which?pf_read_sector(stream?0:buffer+16,count,&got):pf_read(stream?0:buffer+16,count,&got);
    out[0]=result;out[1]=got;out[2]=state.fptr;out[3]=state.curr_clust;out[4]=state.dsect;
    out[5]=state.flag;out[6]=reads;out[7]=fats;out[8]=sectors;out[9]=trace;
}
'''

class BoundedRead(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory(prefix='umk3-sector-read-');out=Path(cls.tmp.name)
        code=out/'read.c';code.write_text(harness((ROOT.parents[1]/'kernel/petitfatfs/pff.c').read_text()))
        flags=['-fsanitize=undefined','-fno-sanitize-recover=undefined'] if os.environ.get('UMK3_DISK_SANITIZE')=='1' else []
        subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-O2','-shared','-fPIC',*flags,str(code),'-o',str(out/'read.so')],check=True,capture_output=True)
        cls.lib=ctypes.CDLL(str(out/'read.so'));cls.call=cls.lib.exercise
        cls.call.argtypes=[ctypes.c_uint8,ctypes.c_uint32,ctypes.c_uint32,ctypes.c_uint8,ctypes.c_uint8,ctypes.c_uint16,ctypes.c_uint8,ctypes.c_uint8,ctypes.c_uint8,ctypes.POINTER(ctypes.c_uint32),ctypes.POINTER(ctypes.c_uint8)]
    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()
    def compare(self,pointer,size,csize,flags,count,failure=0,disabled=0,stream=0):
        self.assertLessEqual(count,512-(pointer&511))
        a=(ctypes.c_uint32*10)();b=(ctypes.c_uint32*10)();x=(ctypes.c_uint8*544)();y=(ctypes.c_uint8*544)()
        self.call(0,pointer,size,csize,flags,count,failure,disabled,stream,a,x)
        self.call(1,pointer,size,csize,flags,count,failure,disabled,stream,b,y)
        self.assertEqual((list(a),bytes(x)),(list(b),bytes(y)),(pointer,size,csize,flags,count,failure,disabled,stream))
        self.assertEqual(bytes(y[:16]),bytes([165])*16)
        self.assertEqual(bytes(y[528:]),bytes([165])*16)
    def test_every_sector_offset_cluster_sizes_eof_and_io_errors(self):
        for offset,base,csize in itertools.product(range(512),(0,65536),(1,2,8,128)):
            left=512-offset
            for count,available,failure in itertools.product(sorted({0,1,min(127,left),min(128,left),left}),sorted({0,1,left,left+1}),range(4)):
                self.compare(base+offset,base+offset+available,csize,1,count,failure)
    def test_disabled_closed_and_forwarding_calls(self):
        for pointer,flags,count,disabled,stream in itertools.product((0,1,511,512,65536),(0,1),(0,1),(0,1),(0,1)):
            self.compare(pointer,pointer+4096,8,flags,count,0,disabled,stream)

if __name__=='__main__':unittest.main()
