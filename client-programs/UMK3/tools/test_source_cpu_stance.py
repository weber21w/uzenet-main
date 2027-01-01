"""Execute drone stance setup over all supplied heaps and raw cursor slots."""
import ctypes,os,subprocess,tempfile,unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from source_combat import CHARACTERS
from source_ground import idle_loop,stance_rates
from source_object_flags import function
from test_source_stance import harness as stance_harness,Trace,NAMES

ROOT=Path(__file__).resolve().parents[1]

def harness():
    # Reuse the original stance_setup/init_anirate/next_anirate bodies.
    text=stance_harness().split('void source_stance(')[0].replace('ADDRESS a5,a7;','ADDRESS a4,a5,a7;')
    setup=function('MKDRONE.C','d_stance_setup')
    # Translate only old compiler cast-lvalues. Raw script words stay 4 bytes;
    # host pointer transport uses uintptr_t, as in test_source_stance.
    changes={
        '((ADDRESS *)current_proc->pa9)--;':'current_proc->pa9--;',
        '((ADDRESS *)current_proc->pa9)+=5;':'current_proc->pa9+=5;',
        'while ((GET_LONG(current_proc->a4)++)!=ANI_JUMP);':
            'while (1) {uint32_t v=*(const uint32_t *)current_proc->a4; current_proc->a4+=sizeof(uint32_t); if(v==ANI_JUMP)break;}',
        '((ADDRESS *)current_proc->a4)-=2;':'current_proc->a4-=2*sizeof(uint32_t);',
        '(ADDRESS)current_proc->pa9=current_proc->a5;':'current_proc->pa9=(const uint32_t *)current_proc->a5;',
    }
    for old,new in changes.items():
        assert setup.count(old)==1,(old,setup.count(old));setup=setup.replace(old,new)
    text+='static void d_stop_me(OBJECT *obj){(void)obj;}\n'
    text+='static void drone_setup(void){'+setup+'}\n'
    return text+r'''
void source_drone_stance(const uint32_t *data,WORD character,uint32_t previous,WORD fields,Trace *out){
    assert(fields<=255&&character<26);OBJECT obj={0x12345678,character,M_MULTIPART};
    memset(&proc,0,sizeof(proc));memset(out,0,sizeof(*out));heap=data;proc.pa8=&obj;proc.pa9=heap+previous/4;
    drone_setup();out->poses[0]=obj.pose;out->cursor=(uint32_t)((const uint8_t *)proc.pa9-(const uint8_t *)heap);
    out->rate=proc.pdata.p_anirate;out->count=proc.pdata.p_anicount;
    for(WORD t=1;t<=fields;t++){next_anirate();out->poses[t]=obj.pose;}
}
'''

class NativeDroneStance(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        d=Disc(next((ROOT/'assets/ps1-data').glob('*Track 01*.bin')));exe=d.get('MK3.EXE')
        cls.fighters=[Fighter(d.get(f'{n}/{n}.BIN'),exe) for n in NAMES];d.file.close()
        cls.tmp=tempfile.TemporaryDirectory(prefix='umk3-drone-stance-');out=Path(cls.tmp.name)
        (out/'original.c').write_text(harness())
        flags=['-fsanitize=undefined','-fno-sanitize-recover=undefined'] if os.environ.get('UMK3_CPU_RNG_SANITIZE')=='1' else []
        r=subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-O2','-shared','-fPIC',*flags,str(out/'original.c'),'-o',str(out/'stance.so')],capture_output=True,text=True)
        if r.returncode:raise RuntimeError(r.stderr)
        cls.lib=ctypes.CDLL(str(out/'stance.so'))
        cls.lib.source_drone_stance.argtypes=[ctypes.c_void_p,ctypes.c_uint16,ctypes.c_uint32,ctypes.c_uint16,ctypes.POINTER(Trace)]
    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()

    def test_every_supplied_raw_cursor_setup_and_two_cycles(self):
        for char,f in zip(CHARACTERS,self.fighters):
            frames,loop=idle_loop(f);self.assertEqual(loop,0);start=f.u32(0);end=start+len(frames)*4
            self.assertEqual([f.u32(start+k*4) for k in range(len(frames))],frames)
            self.assertEqual((f.u32(end),f.u32(end+4)),(1,start))
            rate=stance_rates()[char];fields=len(frames)*rate*2+1;heap=ctypes.create_string_buffer(f.data)
            for previous in (0,start-4,*range(start,end+1,4),end+8):
                trace=Trace();self.lib.source_drone_stance(heap,char,previous,fields,ctypes.byref(trace))
                index=(previous-start)//4 if start<=previous<end else 0
                self.assertEqual((trace.cursor,trace.rate,trace.count),(start+index*4,rate,1),(char,previous))
                self.assertEqual(trace.poses[0],frames[index],(char,previous,'setup displays immediately'))
                self.assertEqual(list(trace.poses)[1:fields+1],[frames[(index+(t-1)//rate)%len(frames)] for t in range(1,fields+1)],(char,previous))

    def test_each_running_stance_phase_maps_next_cursor_including_jump(self):
        for char,f in zip(CHARACTERS,self.fighters):
            frames,_=idle_loop(f);rate=stance_rates()[char];period=len(frames)*rate;start=f.u32(0);heap=ctypes.create_string_buffer(f.data)
            for age in range(1,period+1):
                cursor=start+(((age-1)//rate)+1)*4
                trace=Trace();self.lib.source_drone_stance(heap,char,cursor,period+1,ctypes.byref(trace))
                phase=(((age-1)//rate)+1)*rate
                if phase>=period:phase=0
                expected=[frames[((phase+t)//rate)%len(frames)] for t in range(period+1)]
                self.assertEqual(list(trace.poses)[1:period+2],expected,(char,age,cursor))
                self.assertEqual(trace.poses[0],expected[0])

if __name__=='__main__':unittest.main()
