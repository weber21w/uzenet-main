import sys
from pathlib import Path
import threading
import unittest
from http.client import HTTPConnection
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'server'));sys.path.insert(0,str(ROOT/'tests'))
from checkers_engine import *
from checkers_service import GameService,handler,ThreadingHTTPServer
from chinese_checkers_adapter import ChineseCheckersAdapter
from test_rules import packet
class HTTP(unittest.TestCase):
    def test_shared_mixed_transport(self):
        clock=[0.];service=GameService(clock=lambda:clock[0]);server=ThreadingHTTPServer(('127.0.0.1',0),handler(service));worker=threading.Thread(target=server.serve_forever,daemon=True);worker.start()
        def get(path):
            c=HTTPConnection('127.0.0.1',server.server_port)
            try:c.request('GET',path);r=c.getresponse();return r.status,r.read()
            finally:c.close()
        try:
            adapter=ChineseCheckersAdapter(server.server_port,clock=lambda:clock[0]);token=get('/session')[1].decode()
            def direct(req):return get('/request?session='+token+'&data='+req.hex())
            self.assertEqual(adapter.handle('room',packet(1))[0][3],0)
            self.assertEqual(direct(packet(1))[1][8],PLAYING)
            for turn in range(100):
                clock[0]+=.3;t=service.engine.tables[0];p=t.turn;path=next(legal_paths(t.board,p));req=packet(turn+2,MOVE,rev=t.revision,path=path)
                if p==1:r=adapter.handle('room',req)[0]
                else:status,r=direct(req);self.assertEqual(status,200)
                self.assertEqual(r[3],0);self.assertEqual(list(r[20:141]),t.board)
            bad=bytearray(packet(123));bad[-1]=1;self.assertEqual(direct(bad)[1][3],1)
            self.assertEqual(get('/request?session='+'0'*32+'&data='+packet(1).hex())[0],403)
            self.assertEqual(get('/health')[0],200)
            clock[0]+=181;self.assertEqual(direct(packet(125))[0],403)
        finally:server.shutdown();server.server_close();worker.join()
if __name__=='__main__':unittest.main()
