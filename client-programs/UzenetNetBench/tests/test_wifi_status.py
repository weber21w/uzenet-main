import sys,struct,socket,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from wifi_status import tcp_header
class Headers(unittest.TestCase):
    def packet(self,port=18081):
        ip=bytearray(20);ip[0]=0x45;ip[2:4]=struct.pack('!H',40+528);ip[9]=6;ip[12:16]=socket.inet_aton('10.83.244.186');ip[16:20]=socket.inet_aton('10.83.244.4')
        tcp=bytearray(20);struct.pack_into('!HHII',tcp,0,port,60000,0xfffffff0,33);tcp[12]=0x50
        return bytes(ip+tcp)
    def test_truncated_payload_keeps_sequence_and_original_length(self):
        r=tcp_header(self.packet());self.assertEqual((r['sequence'],r['TCP_bytes'],r['source']), (0xfffffff0,528,'10.83.244.186'))
    def test_ethernet_and_vlan(self):
        p=self.packet();plain=b'\0'*12+b'\x08\x00'+p;tagged=b'\0'*12+b'\x81\x00\0\x02\x08\x00'+p
        self.assertEqual(tcp_header(plain),tcp_header(tagged))
    def test_unrelated_port_and_short_or_invalid_headers(self):
        self.assertIsNone(tcp_header(self.packet(80)))
        for n in range(40):self.assertIsNone(tcp_header(self.packet()[:n]))
        p=bytearray(self.packet());p[6:8]=b'\0\x01';self.assertIsNone(tcp_header(p))
        p=bytearray(self.packet());p[32]=0x10;self.assertIsNone(tcp_header(p))
if __name__=='__main__':unittest.main()
