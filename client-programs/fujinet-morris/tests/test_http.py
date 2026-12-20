import sys,unittest,threading,time
from pathlib import Path
from http.client import HTTPConnection
sys.path[:0]=[str(Path(__file__).resolve().parents[1]/'server'),str(Path(__file__).resolve().parent)]
from morris_engine import *
from morris_service import GameService,handler,ThreadingHTTPServer
from morris_adapter import MorrisAdapter
from test_rules import packet
class HttpTests(unittest.TestCase):
    def test_http_and_uzenet_share_authority(self):
        service=GameService();http=ThreadingHTTPServer(('127.0.0.1',0),handler(service));threading.Thread(target=http.serve_forever,daemon=True).start()
        def get(path):
            c=HTTPConnection('127.0.0.1',http.server_port,timeout=3)
            try:c.request('GET',path);r=c.getresponse();return r.status,r.read()
            finally:c.close()
        try:
            self.assertEqual(get('/health'),(200,b'Morris protocol 20\n'));token=get('/session')[1].decode();adapter=MorrisAdapter(http.server_port);seq=0
            def direct(op=STATE,args=()):
                nonlocal seq
                time.sleep(.21);seq+=1;t=service.engine.tables[0];q=packet(seq,op,rev=t.revision,args=args);code,r=get('/request?session='+token+'&data='+q.hex());self.assertEqual(code,200);self.assertEqual(r[3],0);return r
            direct();r=adapter.handle('peer',packet(1,slot=3))[0];self.assertEqual((r[2],r[9]),(3,1));direct(PLACE,[0]);time.sleep(.21);t=service.engine.tables[0];r=adapter.handle('peer',packet(2,PLACE,rev=t.revision,args=[8],slot=3))[0];self.assertEqual(r[3],0);self.assertEqual(direct()[22:46],bytes(t.board.board))
            self.assertEqual(get('/request?session='+'0'*32+'&data='+packet(99).hex())[0],403);self.assertEqual(get('/request?session='+token+'&data=00')[0],400)
            direct(LEAVE);time.sleep(.21);self.assertEqual(adapter.handle('peer',packet(3,LEAVE,slot=3))[0][3],0)
        finally:http.shutdown();http.server_close()
if __name__=='__main__':unittest.main()
