import struct,sys,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import link_report
def row(n,*v):return '%02u '%n+struct.pack('<6I',*v).hex()+'\n'
class LinkReportTests(unittest.TestCase):
    def test_reason_signal_and_heap(self):
        r=link_report.decode('UZND status=1 pages=2\n'+row(0,0x4ca172be,6,9,0,0,60000)+row(3,(7<<24)|(1<<8)|(256-57),2,3,200,36000,30000))
        self.assertEqual(r['link']['rssi_dbm'],-57);self.assertEqual(r['link']['disconnects'],2)
        self.assertTrue(r['link']['last_reason'].startswith('200 beacon timeout'));self.assertEqual(r['firmware']['build'],'4ca172be')
    def test_retained_stream_record_is_not_read_as_link_state(self):
        self.assertNotIn('link',link_report.decode('UZND status=1 pages=2\n'+row(1,link_report.STREAM_MAGIC,0,0,0,0,0)+row(3,(7<<24)|200,2,3,8,0,0)))
    def test_previous_drop_survives_a_reset(self):
        w=[link_report.FAILURE_MAGIC,0x4ca172be,1,9,61000,8,1,1,1,4000]+[0]*14
        r=link_report.decode('UZND status=0 pages=4\n'+''.join(row(n,*w[6*i:6*i+6])for i,n in enumerate((4,8,9,10))))
        self.assertEqual(r['previous_drop'],dict(build='4ca172be',boot=9,at_ms=61000,reason='8 association left',was_connected=True,connected_at_ms=4000))
    def test_beacon_counters(self):
        p5=row(5,(0x5542<<16)|100,80,70,3|(2<<16),5,10240);p6=row(6,12,900,8100,8000,8050,400|(9<<16))
        r=link_report.decode('UZND status=1 pages=3\n'+p5+p6+row(7,900,880,880,870,0|71<<8|1<<16|50<<24,0xffffffff,))['beacons']
        self.assertEqual((r['timer_resets_from_sibling'],r['sibling_element_ids'],r['timer_resets_from_data']),(870,[0,71,1,50],880))
        self.assertEqual(r['beacons_expected'],100);self.assertEqual(r['probe_replies_at_station'],2)
        self.assertEqual((r['drop_silence_frames'],r['drop_silence_pool_failures']),(400,9))
        self.assertNotIn('beacons',link_report.decode('UZND status=1 pages=2\n'+row(5,1,2,3,4,5,6)+row(6,1,2,3,4,5,6)))
    def test_truncation_and_other_traffic_are_rejected(self):
        for bad in('UZND status=1 pages=2\n'+row(0,1,2,3,4,5,6),'AT\r\n'):
            with self.assertRaises(ValueError):link_report.decode(bad)
if __name__=='__main__':unittest.main()
