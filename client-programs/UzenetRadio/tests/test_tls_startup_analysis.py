"""Independent generated8N1 fixtures for the six-boot survey parser."""
from pathlib import Path
import sys,tempfile,unittest
import numpy as np
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from run_tls_startup import analyze
HW=Path('/home/datastream/dev/uzebox-master/demos/BootloaderUzenet/tools/hardware')
RATE=2000000

def emit(raw,bit,start,data):
    for byte in data:
        for i,v in enumerate([0]+[(byte>>j)&1 for j in range(8)]+[1]):
            if not v:raw[round((start+i/9600)*RATE):round((start+(i+1)/9600)*RATE)]&=np.uint8(255^(1<<bit))
        start+=11/9600

def fixture(missing_query=False,trace=False):
    raw=np.full(RATE*5,255,dtype=np.uint8)
    for i in range(6):
        t=.05+.7*i;cycle=i+1
        emit(raw,0,t,bytes([0xe7,ord('T'),ord('S'),cycle,0xa5^cycle]))
        if not(missing_query and i==0):emit(raw,0,t+.03,b'AT+UNSSL?\r\n')
        extra=b'+UNTRACE:2,2\r\n+UNWIFI:20,0,0\r\n+UNWIFI:500,3,205\r\n+UNSSLSTEP:9,1,2450000,2450000\r\n' if trace else b''
        emit(raw,1,t+.06,extra+b'\r\n+UNSSL:1000,1100,1101,1140,5100,2,1,4,1\r\n+UNSSLERR:1,4000,-1,32784,17168,0,3,8,0,5000,1668\r\n+UNNET:1,1,7,1,0,0\r\n\r\nOK\r\n')
        emit(raw,0,t+.43,b'AT+SYSRAM?\r\n')
        emit(raw,1,t+.445,b'+SYSRAM:27440,5000\r\nOK\r\n')
        emit(raw,0,t+.46,b'AT+UNDIAG?\r\n')
        emit(raw,1,t+.48,b'+UNDIAG:0,0df0adba'+b'00'*20+b'\r\n\r\nOK\r\n')
    emit(raw,0,4.5,b'\xe7TSDONE\x06\xa3')
    return raw

class Survey(unittest.TestCase):
    def run_case(self,missing_query=False,trace=False):
        with tempfile.TemporaryDirectory() as temp:
            p=Path(temp)/'wire.bin';fixture(missing_query,trace).tofile(p);return analyze(p,HW,'baadf00d')
    def test_complete_survey_retains_failures_after_success(self):
        d=self.run_case();self.assertTrue(d['passed']);self.assertEqual(d['completed_by_query'],6);self.assertEqual(d['first_attempt_successes'],0)
        self.assertEqual(d['cycles'][0]['failure_records'][0][4],17168)
        self.assertEqual(d['cycles'][0]['minimum_free_heap'],5000)
        self.assertEqual(d['cycles'][0]['network_policy'],[1,1,7,1,0,0])
    def test_trace_timing_and_wifi_events(self):
        d=self.run_case(trace=True)['cycles'][0]
        self.assertEqual(d['trace_counts'],[2,2]);self.assertEqual(d['wifi_events'],[[20,0,0],[500,3,205]])
        self.assertEqual(d['tls_steps'],[[9,1,2450000,2450000]])
    def test_missing_query_cannot_borrow_next_boot(self):
        with self.assertRaisesRegex(ValueError,'Missing TLS query in cycle 1'):self.run_case(True)
if __name__=='__main__':unittest.main()
