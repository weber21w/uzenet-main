from pathlib import Path
import contextlib,io,json,socket,struct,sys,tempfile,threading,time,types,unittest
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT))
import protocol as nb
import udp_server

class UDPBenchTests(unittest.TestCase):
    def exchange(self,flags=6,no_udp_checksum=False):
        with tempfile.TemporaryDirectory()as folder:
            output=Path(folder)/'output';returned={}
            args=types.SimpleNamespace(output=output,bind='127.0.0.1',port=0,accept_timeout=3,
                seconds=.05,download_rate=24000,settle_seconds=0,no_udp_checksum=no_udp_checksum)
            def serve():
                with contextlib.redirect_stdout(io.StringIO()):returned['report']=udp_server.serve(args)
            worker=threading.Thread(target=serve);worker.start();deadline=time.monotonic()+3
            while not(output/'ready.json').exists():
                self.assertLess(time.monotonic(),deadline);time.sleep(.01)
            port=json.loads((output/'ready.json').read_text())['port']
            def packet(data):return data+struct.pack('<I',nb.crc(data))
            try:
                with socket.socket(socket.AF_INET,socket.SOCK_DGRAM)as client:
                    client.settimeout(3);client.connect(('127.0.0.1',port))
                    client.send(packet(struct.pack('<4sIIHH',b'UZH1',447443,64000000,512,flags)))
                    if flags==6:
                        command=client.recv(4096);nb.checked(command,b'UZC1',32)
                        phase,mode=command[4:6];down,up,rate,timeout,seed=struct.unpack_from('<5I',command,8)
                        self.assertEqual(up,0);self.assertEqual(mode,nb.DOWN)
                        client.send(packet(b'UZA1'+bytes((phase,mode,0,0))))
                        begin=time.monotonic()
                        for seq in range(down):nb.verify_frame(client.recv(4096),phase,seq,seed,nb.DOWN)
                        elapsed=max(1,int((time.monotonic()-begin)*1000000))
                        values=(down*512,0,down,0,0,0,0,0,elapsed,0,0,0)
                        client.send(packet(b'UZR1'+bytes((phase,mode,0,0))+struct.pack('<12I',*values)))
                        end=client.recv(4096);nb.checked(end,b'UZC1',32);self.assertEqual(end[5],0)
            finally:
                worker.join(timeout=5);self.assertFalse(worker.is_alive())
            return returned['report']
    def test_integrity_transfer_uses_UDP_datagrams(self):
        report=self.exchange();self.assertTrue(report['passed'],report);self.assertTrue(report['hello']['udp'])
    def test_TCP_hello_cannot_pass_UDP_listener(self):
        report=self.exchange(flags=2);self.assertFalse(report['passed']);self.assertEqual(report['error']['type'],'ProtocolError')
    def test_application_CRC_still_required_without_UDP_checksum(self):
        report=self.exchange(no_udp_checksum=True);self.assertTrue(report['passed'],report);self.assertFalse(report['UDP_checksum_enabled'])

if __name__=='__main__':unittest.main()
