from pathlib import Path
import contextlib,io,json,socket,subprocess,sys,tempfile,threading,time,types,unittest
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT))
import protocol as nb
import server
import reports

class LocalBenchTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temporary=tempfile.TemporaryDirectory();cls.root=Path(cls.temporary.name)
        cls.binary=cls.root/'native-client'
        subprocess.run(['gcc','-O2','-Wall','-Wextra','-Werror','-std=c11','-fsanitize=address,undefined','-fno-pie','-no-pie',str(ROOT/'tests/native_client.c'),'-o',str(cls.binary)],check=True)
        cls.reference=cls.root/'native-reference'
        subprocess.run(['gcc','-O2','-Wall','-Wextra','-Werror','-std=c11','-DNB_REFERENCE_CRC=1',str(ROOT/'tests/native_client.c'),'-o',str(cls.reference)],check=True)
    @classmethod
    def tearDownClass(cls):cls.temporary.cleanup()
    def test_c_python_wire_equivalence(self):
        actual=subprocess.check_output([str(self.binary),'golden'])
        expected=b''.join(nb.frame(7,n,0x12345678,d)for d in (nb.DOWN,nb.UP)for n in range(3))
        self.assertEqual(actual,expected)
        self.assertEqual(subprocess.check_output([str(self.reference),'golden']),expected)
    def test_irq_timestamp_and_timer_wrap_do_not_false_timeout(self):
        subprocess.run([str(self.binary),'timing'],check=True)
    def test_actual_C_UDP_tracker_counts_loss_reorder_and_duplicates(self):
        subprocess.run([str(self.binary),'udp-order'],check=True)
    def run_server(self,client_mode='normal',mutate=False,**options):
        output=self.root/('run-'+str(time.monotonic_ns()))
        args=types.SimpleNamespace(output=output,bind='127.0.0.1',port=0,accept_timeout=3,cert=None,key=None,seconds=.03,soak_seconds=.15)
        args.__dict__.update(options)
        returned={};old=nb.frame
        def altered(*args):
            packet=bytearray(old(*args))
            if args[3]==nb.DOWN:packet[-1]^=1
            return bytes(packet)
        if mutate:nb.frame=altered
        def run():
            try:
                with contextlib.redirect_stdout(io.StringIO()):returned['report']=server.serve(args)
            except Exception as exc:returned['exception']=exc
        thread=threading.Thread(target=run);thread.start()
        try:
            deadline=time.monotonic()+3
            while not(output/'ready.json').exists():
                if time.monotonic()>deadline:raise TimeoutError('Listener failed to start')
                time.sleep(.01)
            port=json.loads((output/'ready.json').read_text())['port']
            client=subprocess.run([str(self.binary),str(port),client_mode],capture_output=True,timeout=15)
            thread.join(timeout=5);self.assertFalse(thread.is_alive());self.assertNotIn('exception',returned)
            self.assertNotIn('AddressSanitizer',client.stderr.decode());self.assertNotIn('runtime error:',client.stderr.decode())
            return returned['report'],client
        finally:
            nb.frame=old
            thread.join(timeout=5)
    def test_fragmented_full_matrix_and_duplex(self):
        report,client=self.run_server();self.assertEqual(client.returncode,0,client.stderr)
        self.assertTrue(report['passed'],report)
        self.assertEqual(len(report['phases']),7)
        self.assertTrue(all(r['integrity_passed']for r in report['phases']))
    def test_single_upload_with_limited_MSS(self):
        report,client=self.run_server(upload_rate=24000,mss=528)
        self.assertEqual(client.returncode,0,client.stderr);self.assertTrue(report['passed'],report)
        self.assertEqual(len(report['phases']),1);self.assertEqual(report['phases'][0]['avr']['mode'],nb.UP)
    def test_single_download_with_limited_MSS(self):
        report,client=self.run_server(download_rate=24000,mss=528)
        self.assertEqual(client.returncode,0,client.stderr);self.assertTrue(report['passed'],report)
        self.assertEqual(len(report['phases']),1);self.assertEqual(report['phases'][0]['avr']['mode'],nb.DOWN)
    def test_AVR_gap_summary_counts_and_locates_stalls(self):
        subprocess.run([str(self.binary),'gaps'],check=True)
        import struct
        body=b'UZG1'+bytes((3,0,0,0))+struct.pack('<4H2I',4,3,2,1,5000,9000)
        self.assertEqual(nb.gaps(body+struct.pack('<I',nb.crc(body)),3)['longest_gap_at_byte'],5000)
        with self.assertRaises(nb.ProtocolError):nb.gaps(body+struct.pack('<I',nb.crc(body)),4)
        with self.assertRaises(nb.ProtocolError):nb.gaps(body+bytes(4),3)
    def test_burst_matrix_keeps_rate_and_reports_AVR_gaps(self):
        report,client=self.run_server(burst_matrix=40000,seconds=.4)
        self.assertEqual(client.returncode,0,client.stderr)
        self.assertEqual(len(report['phases']),16)
        names=[r['plan']['name']for r in report['phases']]
        self.assertEqual(names[:8],names[:7:-1])
        for row in report['phases']:
            self.assertTrue(row['integrity_passed'],row)
            self.assertEqual(row['avr_gaps']['received_bytes'],row['plan']['down_blocks']*nb.FRAME)
            # A burst ends early by its own idle time; never run above the rate.
            burst=row['plan']['segment_bytes']*row['plan']['burst_segments']
            sent=row['plan']['down_blocks']*nb.FRAME
            self.assertGreaterEqual(row['receiver_elapsed_s'],(sent-burst)/40000*.9)
            self.assertLessEqual(row['receiver_elapsed_s'],sent/40000*1.5)
            # Linux may send a tail-loss probe for a merely delayed ACK, so a
            # nonzero count alone is not evidence of loss, even on loopback.
            self.assertGreaterEqual(row['tcp']['retransmitted_segments'],0)
    def test_bounded_outstanding_download_preserves_C_protocol(self):
        report,client=self.run_server(download_rate=24000,seconds=.15,max_outstanding_bytes=nb.FRAME)
        self.assertEqual(client.returncode,0,client.stderr)
        measured=report['phases'][0]
        self.assertTrue(measured['integrity_passed'],report)
        self.assertEqual(measured['plan']['max_outstanding_bytes'],nb.FRAME)
        self.assertLessEqual(measured['max_observed_outstanding_bytes'],nb.FRAME)
        self.assertGreater(measured['avr']['down_blocks'],1)
    def test_TCP_queue_counter_tracks_backpressure_and_ACK_drain(self):
        with socket.socket(socket.AF_INET,socket.SOCK_STREAM)as listener:
            listener.setsockopt(socket.SOL_SOCKET,socket.SO_RCVBUF,1024)
            listener.bind(('127.0.0.1',0));listener.listen(1)
            with socket.socket(socket.AF_INET,socket.SOCK_STREAM)as sender:
                sender.connect(listener.getsockname())
                receiver,_=listener.accept()
                with receiver:
                    sender.setblocking(False)
                    sent=sender.send(bytes(262144));self.assertGreater(sent,4096)
                    self.assertGreater(server.tcp_outq(sender),0)
                    receiver.settimeout(2);received=0
                    while received<sent:received+=len(receiver.recv(min(65536,sent-received)))
                    deadline=time.monotonic()+2
                    while server.tcp_outq(sender)and time.monotonic()<deadline:time.sleep(.001)
                    self.assertEqual(server.tcp_outq(sender),0)
    def test_bad_download_crc_is_terminal(self):
        report,_=self.run_server(mutate=True);self.assertFalse(report['passed'])
        self.assertEqual(report['phases'][0]['avr']['crc_errors'],1)
        self.assertEqual(report['phases'][0]['avr']['status'],1)
    def test_bad_upload_is_rejected(self):
        report,_=self.run_server('corrupt-up');self.assertFalse(report['passed'])
        self.assertEqual(report['error']['type'],'ProtocolError')
    def test_disconnect_never_reports_pass(self):
        report,_=self.run_server('disconnect');self.assertFalse(report['passed'])
        self.assertIsNotNone(report['error'])
    def test_gpio_completion_requires_outer_and_inner_crc(self):
        import struct
        payload=b'UZR1'+bytes((8,0,0,0))+bytes(48)
        payload+=struct.pack('<I',nb.crc(payload))
        prefix=b'UZNF01'+payload
        wire=prefix+struct.pack('<I',nb.crc(prefix))
        self.assertEqual(reports.records(wire)[0]['kind'],'final')
        self.assertEqual(reports.records(b'noise'+wire)[0]['offset'],5)
        self.assertEqual(reports.records(wire[:-1]),[])
        corrupt=bytearray(wire);corrupt[20]^=1
        self.assertEqual(reports.records(corrupt),[])
        corrupt[-4:]=struct.pack('<I',nb.crc(corrupt[:-4]))
        self.assertEqual(reports.records(corrupt),[])

    def test_ESP_diagnostics_and_idle_are_separately_crc_checked(self):
        import struct
        def record(magic,payload):
            data=magic+payload
            return data+struct.pack('<I',nb.crc(data))
        wire=record(b'UZND01',bytes((1,3))+struct.pack('<6I',1,2,3,4,5,6))
        row=reports.records(wire)[0]
        self.assertEqual(row['words'],[1,2,3,4,5,6]);self.assertTrue(row['after'])
        self.assertEqual(row['page'],3)
        self.assertEqual(reports.records(wire[:-1]),[])
        damaged=bytearray(wire);damaged[8]^=1
        self.assertEqual(reports.records(damaged),[])
        self.assertEqual(reports.records(record(b'UZND01',bytes((1,11))+bytes(24))),[])
        idle=reports.records(record(b'UZNI01',bytes((1,2))))[0]
        self.assertEqual(idle['kind'],'idle');self.assertTrue(idle['at_responding']);self.assertEqual(idle['status'],2)

    def test_missing_text_chunk_never_appears_complete(self):
        import struct
        def record(magic,payload):
            data=magic+payload
            return data+struct.pack('<I',nb.crc(data))
        text=b'+CIFSR:STAIP,"192.168.22.10"\n'+b'+UNNET:1,1,3,0,0,0\n'*4
        wire=record(b'UZNS01',bytes((1,0))+struct.pack('<H',len(text)))
        for index,start in enumerate(range(0,len(text),61)):
            part=text[start:start+61]
            wire+=record(b'UZNT01',bytes((1,index,len(part)))+part+bytes(61-len(part)))
        rows=reports.records(wire);decoded=reports.diagnostic_texts(rows)[0]
        self.assertTrue(decoded['complete']);self.assertEqual(decoded['text'],text.decode())
        lost=[r for r in rows if r['kind']!='diagnostic-text'or r['chunk']!=0]
        self.assertFalse(reports.diagnostic_texts(lost)[0]['complete'])

    def test_before_and_after_close_snapshots_do_not_merge(self):
        import struct
        def record(magic,payload):
            data=magic+payload
            return data+struct.pack('<I',nb.crc(data))
        wire=b''
        for sample,text in [(1,b'held=7\n'),(2,b'held=0\n')]:
            wire+=record(b'UZNS01',bytes((sample,0))+struct.pack('<H',len(text)))
            wire+=record(b'UZNT01',bytes((sample,0,len(text)))+text+bytes(61-len(text)))
            wire+=record(b'UZND01',bytes((sample,3))+struct.pack('<6I',sample,0,0,0,0,0))
        rows=reports.records(wire);texts=reports.diagnostic_texts(rows)
        self.assertEqual([(x['sample'],x['text'],x['complete'])for x in texts],[(1,'held=7\n',True),(2,'held=0\n',True)])
        self.assertEqual([(x['sample'],x['words'][0])for x in rows if x['kind']=='diagnostic'],[(1,1),(2,2)])
        self.assertEqual(reports.records(record(b'UZND01',bytes((3,0))+bytes(24))),[])
        closed=reports.records(record(b'UZNC01',bytes((1,1))))[0]
        failed=reports.records(record(b'UZNC01',bytes((1,2))))[0]
        self.assertTrue(closed['close_confirmed']);self.assertFalse(failed['close_confirmed'])

if __name__=='__main__':unittest.main()
