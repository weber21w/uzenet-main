import sys,unittest,threading,time
from pathlib import Path
from http.client import HTTPConnection
sys.path[:0]=[str(Path(__file__).resolve().parents[1]/'server'),str(Path(__file__).resolve().parent)]
from blokus_service import GameService,handler,ThreadingHTTPServer
from blokus_adapter import BlokusAdapter
from test_rules import packet
class HttpTests(unittest.TestCase):
    def test_direct_clients_and_uzenet_share_state(self):
        service=GameService();http=ThreadingHTTPServer(('127.0.0.1',0),handler(service));threading.Thread(target=http.serve_forever,daemon=True).start()
        def get(path):
            c=HTTPConnection('127.0.0.1',http.server_port,timeout=3)
            try:c.request('GET',path);r=c.getresponse();return r.status,r.read()
            finally:c.close()
        try:
            self.assertEqual(get('/health'),(200,b'Blokus protocol 15\n'));token=get('/session')[1].decode();seq=0
            def direct(op=1,args=()):
                nonlocal seq
                time.sleep(.21);seq+=1;t=service.engine.tables[0];q=packet(seq,op,rev=t.revision,args=args);code,r=get('/request?session='+token+'&data='+q.hex());self.assertEqual(code,200);self.assertEqual(r[3],0);return r
            self.assertEqual(direct()[9],0)
            adapter=BlokusAdapter(http.server_port);r=adapter.handle('peer',packet(1,slot=3))[0];self.assertEqual((r[2],r[9]),(3,1))
            direct(7);r=direct(2,[152,0,0]);self.assertEqual(r[8+14]&15,1)
            self.assertEqual(get('/request?session='+'0'*32+'&data='+packet(99).hex())[0],403)
            self.assertEqual(get('/request?session='+token+'&data=00')[0],400)
            self.assertEqual(get('/request?session='+token+'&data='+packet(99).hex()+'&data=00')[0],400)
            time.sleep(.22);t=service.engine.tables[0];r=adapter.handle('peer',packet(2,5,rev=t.revision,slot=3))[0];self.assertEqual(r[3],0);direct(5)
        finally:http.shutdown();http.server_close()
if __name__=='__main__':unittest.main()
