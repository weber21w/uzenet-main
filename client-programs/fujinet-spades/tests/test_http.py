import sys,unittest,threading,time,random
from pathlib import Path
from http.client import HTTPConnection
sys.path[:0]=[str(Path(__file__).resolve().parents[1]/'server'),str(Path(__file__).resolve().parent)]
from spades_engine import *
from spades_service import GameService,handler,ThreadingHTTPServer
from spades_adapter import SpadesAdapter
from test_rules import packet
class HttpTests(unittest.TestCase):
    def test_direct_and_uzenet_partner_share_private_game(self):
        service=GameService(SpadesEngine(rng=random.Random(197)));http=ThreadingHTTPServer(('127.0.0.1',0),handler(service));threading.Thread(target=http.serve_forever,daemon=True).start()
        def get(path):
            c=HTTPConnection('127.0.0.1',http.server_port,timeout=3)
            try:c.request('GET',path);r=c.getresponse();return r.status,r.read()
            finally:c.close()
        try:
            self.assertEqual(get('/health'),(200,b'Spades protocol 19\n'));token=get('/session')[1].decode();seq=0;adapter=SpadesAdapter(http.server_port)
            def direct(op=STATE,args=()):
                nonlocal seq
                time.sleep(.21);seq+=1;t=service.engine.tables[0];code,r=get('/request?session='+token+'&data='+packet(seq,op,rev=t.revision,args=args).hex());self.assertEqual((code,r[3]),(200,0));return r
            direct();direct(CONFIG,[2,1,0]);r=adapter.handle('friend',packet(1,slot=3))[0];self.assertEqual((r[2],r[9]),(3,2));direct(FILL_START);t=service.engine.tables[0];self.assertEqual(direct()[68:81],bytes(t.board.hand[0]));time.sleep(.21);r=adapter.handle('friend',packet(2,rev=t.revision,slot=3))[0];self.assertEqual(r[68:81],bytes(t.board.hand[2]));self.assertEqual(r[8+78:8+130],bytes([255])*52)
            self.assertEqual(get('/request?session='+'0'*32+'&data='+packet(99).hex())[0],403);self.assertEqual(get('/request?session='+token+'&data=00')[0],400);direct(LEAVE);time.sleep(.21);self.assertEqual(adapter.handle('friend',packet(3,LEAVE,rev=t.revision,slot=3))[0][3],0)
        finally:http.shutdown();http.server_close()
if __name__=='__main__':unittest.main()
