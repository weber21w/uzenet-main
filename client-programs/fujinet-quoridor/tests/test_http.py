import unittest,sys,threading
from pathlib import Path
from http.client import HTTPConnection
ROOT=Path(__file__).resolve().parents[1];sys.path[:0]=[str(ROOT/'server'),str(ROOT/'tests')]
from quoridor_engine import *
from quoridor_rules import choose_bot
from quoridor_service import GameService,handler,ThreadingHTTPServer
from quoridor_adapter import QuoridorAdapter
from test_rules import packet
from test_engine import First
class HTTP(unittest.TestCase):
    def test_full_mixed_match_rematch_and_expiry(self):
        clock=[0.];service=GameService(QuoridorEngine(lambda:clock[0],First()),clock=lambda:clock[0]);http=ThreadingHTTPServer(('127.0.0.1',0),handler(service));worker=threading.Thread(target=http.serve_forever,daemon=True);worker.start()
        def get(path):
            c=HTTPConnection('127.0.0.1',http.server_port,timeout=5)
            try:c.request('GET',path);r=c.getresponse();return r.status,r.read()
            finally:c.close()
        try:
            adapter=QuoridorAdapter(http.server_port,clock=lambda:clock[0]);token=get('/session')[1].decode();seq=[0,0]
            def call(p,op=STATE,args=()):
                clock[0]+=.3;seq[p]+=1;t=service.engine.tables[0];req=packet(seq[p],op,rev=t.revision,args=args)
                if p==0:reply=adapter.handle('room',req)[0]
                else:
                    status,reply=get('/request?session='+token+'&data='+req.hex());self.assertEqual(status,200)
                self.assertEqual(reply[3],0);return reply[8:]
            call(0);call(1);seed=197;t=service.engine.tables[0]
            for turn in range(400):
                p=t.board.turn;(op,args),seed=choose_bot(t.board,2,seed,t.previous[p]);state=call(0 if p==0 else 1,op,args)
                self.assertEqual(state[14:38],t.board.pack()[:24])
                if t.phase==WON:break
            else:self.fail('Mixed HTTP/Room match did not finish')
            call(0,READY);call(1,READY);self.assertEqual(t.phase,PLAYING);self.assertEqual(sum(t.board.stock),20)
            self.assertEqual(get('/request?session='+'0'*32+'&data='+packet(1).hex())[0],403)
            clock[0]+=181;self.assertEqual(get('/request?session='+token+'&data='+packet(1).hex())[0],403);self.assertEqual(get('/health')[0],200)
        finally:http.shutdown();http.server_close();worker.join()
if __name__=='__main__':unittest.main()
