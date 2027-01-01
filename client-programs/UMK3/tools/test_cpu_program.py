"""Compact decisions versus execution of the original MKDRONE C bodies."""
import ctypes,itertools,os,random,subprocess,tempfile,unittest
from pathlib import Path
from source_cpu_program import program
from test_source_cpu_attack import Input
import test_source_cpu_attack as native_attack
from test_source_cpu_arrival import PARENTS
import test_source_cpu_arrival as native_arrival
from test_source_cpu_random import State

ROOT=Path(__file__).resolve().parents[1]
def entry_for(parent,entries):
    return entries['close'] if parent==10 else entries['run'] if parent in (11,17) else entries['cross'] if parent==4 else 128|19 if parent==8 else 128

class CpuProgram(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.blob,cls.entries,cls.info=program();cls.data=(ctypes.c_uint8*len(cls.blob)).from_buffer_copy(cls.blob)
        cls.tmp=tempfile.TemporaryDirectory(prefix='umk3-cpu-program-');out=Path(cls.tmp.name)
        flags=['-fsanitize=undefined','-fno-sanitize-recover=undefined'] if os.environ.get('UMK3_CPU_RNG_SANITIZE')=='1' else []
        subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-O2','-shared','-fPIC',*flags,
            *[str(ROOT/'tools/reference'/n) for n in ('cpu_program.c','cpu_random.c')],'-o',str(out/'program.so')],check=True,capture_output=True)
        cls.lib=ctypes.CDLL(str(out/'program.so'));cls.execute=cls.lib.umk3_cpu_program
        cls.execute.argtypes=[ctypes.POINTER(State),ctypes.POINTER(Input),ctypes.POINTER(ctypes.c_uint8),ctypes.c_uint8,ctypes.c_uint16,ctypes.c_uint8];cls.execute.restype=ctypes.c_uint8
        native_attack.NativeAttack.setUpClass();native_arrival.NativeArrival.setUpClass()
    @classmethod
    def tearDownClass(cls):
        native_attack.NativeAttack.tearDownClass();native_arrival.NativeArrival.tearDownClass();cls.tmp.cleanup()
    def compare(self,initial,value,parent=None,remaining=0,short=0):
        a=State(*initial);b=State(*initial)
        entry=self.entries['attack'] if parent is None else entry_for(parent,self.entries)
        actual=self.execute(ctypes.byref(a),ctypes.byref(value),self.data,entry,remaining,short)
        expected=native_attack.NativeAttack.lib.native_source_attack(ctypes.byref(b),ctypes.byref(value)) if parent is None else native_arrival.NativeArrival.lib.native_source_arrive(ctypes.byref(b),ctypes.byref(value),parent,remaining,short)
        self.assertEqual((actual,bytes(a)),(expected,bytes(b)),(initial,bytes(value),parent,remaining,short))
        return actual
    def test_attack_boundaries_all_native_profiles(self):
        r=random.Random(94201);covered=set()
        for distance,difficulty,flags,clock in itertools.product((0,54,55,56,95,96,97,191,192,193,65535),range(10),itertools.product((0,1),repeat=4),(3,4)):
            for _ in range(2):covered.add(self.compare([r.randrange(65536) for _ in range(3)],Input(distance,difficulty,*flags,clock)))
        self.assertEqual(covered,set(range(1,19)))
    def test_arrival_all_profiles_flags_and_counter_edges(self):
        r=random.Random(94202);covered=set()
        for parent,difficulty,flags,remaining in itertools.product(PARENTS,range(10),itertools.product((0,1),repeat=5),(0,1,64,6400)):
            airborne,towards,kano,short,cornered=flags
            covered.add(self.compare([r.randrange(65536) for _ in range(3)],Input(r.randrange(260),difficulty,cornered,airborne,towards,kano,r.randrange(10)),parent,remaining,short))
        self.assertEqual(covered,{1,2,3,4,5,6,7,8,9,15,16,17,19,20})
    def test_invalid_profile_and_unknown_node_do_not_use_rng(self):
        for difficulty in range(10,256):
            a=State(1,2,3);self.assertEqual(self.execute(ctypes.byref(a),ctypes.byref(Input(1,difficulty,0,0,0,0,9)),self.data,0,0,0),0);self.assertEqual(bytes(a),bytes(State(1,2,3)))
        bad=(ctypes.c_uint8*4)(255,0,0,0);a=State(1,2,3)
        self.assertEqual(self.execute(ctypes.byref(a),ctypes.byref(Input(1,4,0,0,0,0,9)),bad,0,0,0),0);self.assertEqual(bytes(a),bytes(State(1,2,3)))
    def test_stateful_mixed_entries_preserve_rng(self):
        r=random.Random(21);state=[0x8000,0x7fff,0xffff]
        for _ in range(4096):
            value=Input(r.randrange(260),r.randrange(10),*[r.randrange(2) for _ in range(4)],r.randrange(10))
            parent=r.choice((None,*PARENTS));remaining=r.randrange(65);short=r.randrange(2)
            a=State(*state);b=State(*state)
            entry=self.entries['attack'] if parent is None else entry_for(parent,self.entries)
            actual=self.execute(ctypes.byref(a),ctypes.byref(value),self.data,entry,remaining,short)
            expected=native_attack.NativeAttack.lib.native_source_attack(ctypes.byref(b),ctypes.byref(value)) if parent is None else native_arrival.NativeArrival.lib.native_source_arrive(ctypes.byref(b),ctypes.byref(value),parent,remaining,short)
            self.assertEqual((actual,bytes(a)),(expected,bytes(b)));state=[a.first,a.second,a.addend]
    def test_pure_branch_cycle_is_bounded(self):
        bad=(ctypes.c_uint8*4)(3,0,0,0);a=State(1,2,3)
        self.assertEqual(self.execute(ctypes.byref(a),ctypes.byref(Input(1,4,0,0,0,0,9)),bad,0,0,0),0);self.assertEqual(bytes(a),bytes(State(1,2,3)))
    def test_program_fits_available_combat_tail(self):
        self.assertEqual(len(self.blob),211)
        self.assertLessEqual(len(self.blob),236)
        self.assertEqual(self.info['nodes'],30)

if __name__=='__main__':unittest.main()
