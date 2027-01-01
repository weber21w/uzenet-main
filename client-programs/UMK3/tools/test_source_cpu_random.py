"""Source-derived PS1 gameplay RNG oracle versus portable C (including UBSan)."""
import ctypes,itertools,os,random,subprocess,tempfile,unittest
from pathlib import Path
from source_cpu_random import evidence
ROOT=Path(__file__).resolve().parents[1]
class State(ctypes.Structure):
    _fields_=[(name,ctypes.c_uint16) for name in ('first','second','addend')]
def signed(word):return word if word<32768 else word-65536
def next_word(words):
    first,second,addend=map(signed,words)
    result=(((first^((second<<5)+(addend<<3)-1))-second)^addend)&65535
    updated=(addend+1)&65535
    if signed(updated)>second:updated=(updated+1)&65535
    words[:]=[second&65535,result,updated]
    return result
def product(words):return (signed(next_word(words))*signed(next_word(words)))&0xffffffff
class NativeRandom(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory(prefix='umk3-native-random-')
        library=Path(cls.tmp.name)/'random.so'
        flags=['-fsanitize=undefined','-fno-sanitize-recover=undefined'] if os.environ.get('UMK3_CPU_RNG_SANITIZE')=='1' else []
        subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-O2','-shared','-fPIC',*flags,str(ROOT/'tools/reference/cpu_random.c'),'-o',str(library)],check=True,capture_output=True)
        cls.lib=ctypes.CDLL(str(library))
        for name,args,result in [('seed',[ctypes.POINTER(State),ctypes.c_uint16,ctypes.c_uint16],None),('nrand',[ctypes.POINTER(State)],ctypes.c_uint16),('random',[ctypes.POINTER(State)],ctypes.c_uint32),('randu',[ctypes.POINTER(State),ctypes.c_uint32],ctypes.c_uint32),('randper',[ctypes.POINTER(State),ctypes.c_uint16],ctypes.c_uint8)]:
            f=getattr(cls.lib,'umk3_'+('random_seed' if name=='seed' else name));f.argtypes=args;f.restype=result
    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()
    def state_matches(self,state,words):self.assertEqual([state.first,state.second,state.addend],words)
    def test_source_contract_and_state_size(self):
        self.assertEqual(evidence()['state_bytes'],ctypes.sizeof(State))
        self.assertFalse(evidence()['production_integrated'])
    def test_seed_signed32_product_and_truncation_toward_zero(self):
        values=(0,1,2,3,32766,32767,32768,32769,65533,65534,65535)
        for a,b in itertools.product(values,repeat=2):
            state=State();self.lib.umk3_random_seed(ctypes.byref(state),a,b)
            p=signed(a)*signed(b);quotient=(abs(p)//3)*(-1 if p<0 else 1)
            self.state_matches(state,[a,b,quotient&65535])
    def test_every_word_at_signed_compare_and_wrap_boundaries(self):
        for lane in range(3):
            for value in range(65536):
                words=[0x8000,0x7fff,0xffff];words[lane]=value;state=State(*words)
                expected=next_word(words)
                self.assertEqual(self.lib.umk3_nrand(ctypes.byref(state)),expected,(lane,value));self.state_matches(state,words)
    def test_long_streams_preserve_all_six_bytes(self):
        rng=random.Random(94201)
        for stream in range(32):
            words=[rng.randrange(65536) for _ in range(3)];state=State(*words)
            for step in range(2048):
                self.assertEqual(self.lib.umk3_nrand(ctypes.byref(state)),next_word(words),(stream,step));self.state_matches(state,words)
    def test_unsigned_long_products_and_random_consumption(self):
        values=(0,1,2,32767,32768,65534,65535)
        negative=0
        for initial in itertools.product(values,repeat=3):
            words=list(initial);state=State(*initial);expected=product(words)
            negative+=int(expected>=0x80000000)
            self.assertEqual(self.lib.umk3_random(ctypes.byref(state)),expected);self.state_matches(state,words)
            for limit in (0,1,2,3,5,1000,65535,0x80000000,0xffffffff):
                words=list(initial);state=State(*initial);expected=product(words)%limit+1 if limit else 0
                self.assertEqual(self.lib.umk3_randu(ctypes.byref(state),limit),expected);self.state_matches(state,words)
        self.assertGreater(negative,0)
    def test_probability_extremes_still_consume_two_words(self):
        for probability in range(1001):
            words=[probability,0x8000,0x7fff];state=State(*words)
            expected=int(((product(words)>>7)%1000)<probability)
            self.assertEqual(self.lib.umk3_randper(ctypes.byref(state),probability),expected);self.state_matches(state,words)
if __name__=='__main__':unittest.main()
