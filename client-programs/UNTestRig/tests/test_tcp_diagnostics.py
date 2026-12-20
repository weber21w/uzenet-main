"""Cross-check Linux field offsets against the installed C ABI and a live socket."""
import shutil,socket,subprocess,sys,tempfile,time,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from tcp_diagnostics import linux_tcp_info


@unittest.skipUnless(sys.platform.startswith('linux') and shutil.which('cc'), 'Linux C ABI required')
class TcpInfoTests(unittest.TestCase):
    def test_native_header_and_shorter_kernel_versions(self):
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp)
            (root/'fixture.c').write_text('''#include <linux/tcp.h>
#include <stdio.h>
int main(void) {
 struct tcp_info t={0};
 t.tcpi_state=1; t.tcpi_rto=250000; t.tcpi_snd_mss=1440;
 t.tcpi_unacked=3; t.tcpi_rtt=12345; t.tcpi_snd_cwnd=7;
 t.tcpi_total_retrans=2; t.tcpi_bytes_acked=1234567890123ULL;
 t.tcpi_notsent_bytes=45678; t.tcpi_busy_time=1234567;
 t.tcpi_rwnd_limited=345678; t.tcpi_sndbuf_limited=456;
 t.tcpi_bytes_sent=98765; t.tcpi_bytes_retrans=2880; t.tcpi_snd_wnd=53248;
 return fwrite(&t,1,sizeof t,stdout)!=sizeof t;
}''')
            subprocess.run(['cc','-Wall','-Wextra','-Werror',str(root/'fixture.c'),'-o',str(root/'fixture')],check=True)
            data=subprocess.check_output([str(root/'fixture')])
        d=linux_tcp_info(data)
        for key,value in dict(state=1,rto_us=250000,send_mss_bytes=1440,unacked_segments=3,
            rtt_us=12345,congestion_window_segments=7,total_retransmissions=2,
            bytes_acked=1234567890123,not_sent_bytes=45678,busy_us=1234567,
            recv_window_limited_us=345678,send_buffer_limited_us=456,
            bytes_sent=98765,retransmitted_bytes=2880,send_window_bytes=53248).items():
            self.assertEqual(d[key],value,key)
        self.assertNotIn('bytes_acked',linux_tcp_info(data[:104]))
        self.assertNotIn('not_sent_bytes',linux_tcp_info(data[:147]))
        self.assertEqual(linux_tcp_info(data[:148])['not_sent_bytes'],45678)
        self.assertNotIn('send_window_bytes',linux_tcp_info(data[:231]))
        with self.assertRaises(ValueError):linux_tcp_info(data[:103])

    def test_loopback_acknowledgements(self):
        with socket.socket() as listener:
            listener.bind(('127.0.0.1',0));listener.listen(1)
            with socket.create_connection(listener.getsockname()) as sender:
                receiver,_=listener.accept()
                with receiver:
                    before=linux_tcp_info(sender.getsockopt(socket.IPPROTO_TCP,socket.TCP_INFO,256))
                    payload=b'known test data'*90;sender.sendall(payload)
                    received=bytearray()
                    while len(received)<len(payload):received+=receiver.recv(len(payload)-len(received))
                    self.assertEqual(received,payload)
                    deadline=time.monotonic()+2
                    while True:
                        after=linux_tcp_info(sender.getsockopt(socket.IPPROTO_TCP,socket.TCP_INFO,256))
                        if after['bytes_acked']>=before['bytes_acked']+len(payload):break
                        self.assertLess(time.monotonic(),deadline);time.sleep(.01)
                    self.assertGreaterEqual(after['bytes_sent']-before['bytes_sent'],len(payload))
                    self.assertGreater(after['send_window_bytes'],0)


if __name__=='__main__':unittest.main()
