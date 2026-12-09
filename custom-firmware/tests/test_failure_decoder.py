import sys,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from decode_failure_record import decode,decode_close
from read_radio_debug import reports

class FailureDecode(unittest.TestCase):
    def test_stream_summary_does_not_replace_failure_record(self):
        stream=[0x53545231,123,7,300000,9000,4000,15000,8000,
                1460,40,123456,124000,100,0x04030201,(25<<16)|1005,
                (0xabcd<<16)|(6<<8)|208,2048,0]
        failure=[0x4e465231,123,0]+[0]*21
        rows=[dict(uid=273,time=100,page=0,words=[123,2,8,0,123,50])]
        rows += [dict(uid=273,time=100,page=p,words=stream[(p-1)*6:p*6]) for p in (1,2,3)]
        rows += [dict(uid=273,time=100,page=p,words=failure[i*6:i*6+6]) for i,p in enumerate((4,8,9,10))]
        decoded=list(reports(rows,273))
        self.assertEqual([r['format'] for r in decoded],['STR1','NFR1'])
        self.assertEqual(decoded[0]['boots_before_report'],1)
        self.assertEqual(decoded[0]['wifi']['last_rssi_dbm'],-48)
        self.assertEqual(decoded[0]['wifi']['ap_tag'],'abcd')
        self.assertEqual(decoded[0]['uart']['rx_buffer_full'],2)
        self.assertEqual(decoded[0]['sampled_heap']['min_largest8'],4000)
        self.assertEqual(decoded[0]['sampler']['max_heap_probe_us'],25)
    def test_frozen_report_and_audio_page(self):
        w=[0x4e465231,0x12345678,7,
           5,5000,200,1,1,1,1000,
           5,6000,2500,4000,5500,0x03ffffb0,104,
           4,700,-1&0xffffffff,0x8010,0x2700,8,0xffff0003]
        result=decode(w)
        self.assertEqual(result['wifi']['was_associated'],True)
        self.assertEqual(result['io']['result'],-80)
        self.assertTrue(result['io']['failure_observed'])
        self.assertFalse(result['io']['peer_eof'])
        self.assertEqual(result['io']['receive_age_ms'],3500)
        self.assertEqual(result['tls']['handshake_state'],-1)
        rows=[dict(uid=273,time=100,page=0,words=[123,2,6,0,123,50])]
        rows+=[dict(uid=273,time=100+i,page=p,words=w[i*6:i*6+6]) for i,p in enumerate([4,8,9,10])]
        rows.insert(3,dict(uid=273,time=101,page=11,words=[0]*6))
        decoded=list(reports(rows,273))
        self.assertEqual(len(decoded),1)
        self.assertEqual(decoded[0]['reporting_boot'],6)
        self.assertEqual(decoded[0]['wifi']['boot'],5)
        self.assertEqual(decoded[0]['tls']['boot'],4)
        self.assertTrue(decoded[0]['wifi']['from_immediately_previous_boot'])
        self.assertEqual(decoded[0]['tls']['boots_before_report'],2)
        self.assertFalse(decoded[0]['tls']['from_immediately_previous_boot'])
    def test_no_fabricated_failure(self):
        self.assertEqual(decode([0x4e465231,123,0]+[0]*21),dict(format='NFR1',source_build='0000007b'))
        with self.assertRaises(ValueError):decode([0]*24)
    def test_allocation_details(self):
        words=[0x4e465231,123,8]+[0]*14+[7,100,2,45,1000,2000,800]
        result=decode(words)
        self.assertNotIn('tls',result)
        self.assertTrue(result['tls_buffer']['recovered'])
        self.assertEqual(result['tls_buffer']['requested_bytes'],45)
        self.assertEqual(result['tls_buffer']['free_heap8'],1000)
    def test_reset_and_poll(self):
        words=[0x4e465231,123,18]+[0]*14+[7,100,0x40212345,4,1000,2000,(34567<<16)|1]
        words[15]=0x06000000
        result=decode(words)
        self.assertFalse(result['io']['peer_eof'])
        self.assertTrue(result['io']['poll_timeout'])
        self.assertEqual(result['tcp_reset']['caller'],'0x40212345')
        self.assertTrue(result['tcp_reset']['via_tcp_abort'])
        self.assertEqual(result['tcp_reset']['remote_port'],34567)
    def test_close_provenance_without_changing_old_pages(self):
        close=[0x4e434c31,123,7,120,0x10003,0x40211111,0x40222222,0,0x100003,100,0x04ff8100,0]
        result=decode_close(close)
        self.assertEqual(result['operation'],'TLS delete')
        self.assertEqual(result['socket'],3)
        self.assertEqual(result['callers'],['0x40211111','0x40222222',None])
        self.assertEqual(result['last_io_result'],-0x7f00)
        self.assertEqual((result['connection_state'],result['handshake_state']),(3,16))
        words=[0x4e465231,123,0]+[0]*21
        rows=[dict(uid=273,time=100,page=0,words=[123,2,8,0,123,50])]
        for page,data in [(4,words[:6]),(5,close[:6]),(6,close[6:]),(8,words[6:12]),(9,words[12:18]),(10,words[18:])]:
            rows.append(dict(uid=273,time=100,page=page,words=data))
        decoded=list(reports(rows,273))
        self.assertEqual(len(decoded),1)
        self.assertEqual(decoded[0]['close_request']['last_io_operation'],'TLS write')
        self.assertTrue(decoded[0]['close_request']['from_immediately_previous_boot'])
        with self.assertRaises(ValueError):decode_close([0]*12)
    def test_heap_failure_provenance(self):
        words=[0x4e465231,123,2]+[0]*21
        words[15]=0x0722fb18;words[16]=2988
        r=decode(words)['io']
        self.assertEqual(r['allocation_caller'],'0x4022fb18')
        self.assertEqual(r['requested_bytes'],2988)
        self.assertIsNone(r['system_errno'])
        close=[0x4e434c31,123,7,120,0x10003,0x40211111,0,0,0,100,0x0722fb18,2988]
        r=decode_close(close)
        self.assertEqual(r['allocation_caller'],'0x4022fb18')
        self.assertEqual(r['last_io_operation'],'heap allocation failure')

if __name__=='__main__':unittest.main()
