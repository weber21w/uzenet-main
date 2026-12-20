import sys,unittest,threading,time,random
from pathlib import Path
from http.client import HTTPConnection
sys.path[:0]=[str(Path(__file__).resolve().parents[1]/'server'),str(Path(__file__).resolve().parent)]
from cribbage_engine import *
from cribbage_service import GameService,handler,ThreadingHTTPServer
from cribbage_adapter import CribbageAdapter
from test_rules import packet
class HttpTests(unittest.TestCase):
    def test_shared_http_and_uzenet_private_match(self):
        service=GameService(CribbageEngine(rng=random.Random(197)));http=ThreadingHTTPServer(('127.0.0.1',0),handler(service));threading.Thread(target=http.serve_forever,daemon=True).start()
        def get(path):
            c=HTTPConnection('127.0.0.1',http.server_port,timeout=3)
            try:c.request('GET',path);r=c.getresponse();return r.status,r.read()
            finally:c.close()
        try:
            self.assertEqual(get('/health'),(200,b'Cribbage protocol 18\n'));token=get('/session')[1].decode();adapter=CribbageAdapter(http.server_port);seq=0
            def direct(op=STATE,args=()):
                nonlocal seq
                time.sleep(.21);seq+=1;t=service.engine.tables[0];q=packet(seq,op,rev=t.revision,args=args);code,r=get('/request?session='+token+'&data='+q.hex());self.assertEqual(code,200);self.assertEqual(r[3],0);return r
            direct();r=adapter.handle('peer',packet(1,slot=3))[0];self.assertEqual((r[2],r[9]),(3,1));t=service.engine.tables[0];self.assertEqual(r[37:43],bytes(t.board.hand[1]));self.assertEqual(direct()[37:43],bytes(t.board.hand[0]));direct(DISCARD,[0,1]);time.sleep(.21);r=adapter.handle('peer',packet(2,DISCARD,rev=t.revision,args=[0,1],slot=3))[0];self.assertEqual(r[3],0);self.assertEqual(r[51:55],bytes([255])*4)
            self.assertEqual(get('/request?session='+'0'*32+'&data='+packet(99).hex())[0],403);self.assertEqual(get('/request?session='+token+'&data=00')[0],400);direct(LEAVE);time.sleep(.21);self.assertEqual(adapter.handle('peer',packet(3,LEAVE,rev=t.revision,slot=3))[0][3],0)
        finally:http.shutdown();http.server_close()
if __name__=='__main__':unittest.main()
