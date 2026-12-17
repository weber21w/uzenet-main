#!/usr/bin/env python3
"""Fault/retry/race tests for the durable decision engine, independent of UART."""
import json
from pathlib import Path
import sys
import tempfile
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'server'))
from oregon_trades import TradeStore,TERMS,OPEN,COMMITTED,ABORTED
from oregon_service import OregonService,Traveler
ROOT=Path(__file__).resolve().parents[1]

def main():
    checks=[]
    with tempfile.TemporaryDirectory(prefix='oregon-trade-') as d:
        path=Path(d)/'trades.db';store=TradeStore(path)
        terms=TERMS.pack(2,20,6,30);reverse=TERMS.pack(6,30,2,20)
        tid=store.propose(42,43,terms);assert tid
        assert store.propose(42,43,terms)==tid
        assert store.propose(43,42,reverse) is None
        assert store.get(44,tid) is None and store.confirm(44,tid,terms) is None
        assert store.confirm(42,tid,TERMS.pack(2,21,6,30))['ca']==0
        assert store.confirm(42,tid,reverse)['ca']==0
        assert store.confirm(42,tid,terms)['state']==OPEN
        store.close();store=TradeStore(path) # Drop reply and restart service.
        assert store.get(42,tid)['ca']==1
        assert store.confirm(42,tid,terms)['state']==OPEN
        assert store.confirm(43,tid,reverse)['state']==COMMITTED
        store.close();store=TradeStore(path) # Drop COMMIT reply and restart.
        for _ in range(20):
            assert store.confirm(43,tid,reverse)['state']==COMMITTED
            assert store.cancel(42,tid)['state']==COMMITTED
            assert store.get(42,tid)['state']==COMMITTED
        store.expire(lambda a,b:False)
        assert store.get(43,tid)['state']==COMMITTED
        assert store.propose(42,43,terms)==tid # Unacknowledged commit blocks reuse.
        assert store.acknowledge(42,tid)['aa']==1
        assert store.propose(42,43,terms)==tid # Reuse the receipt while the other party recovers.
        assert store.acknowledge(43,tid)['ab']==1
        tid2=store.propose(42,43,terms);assert tid2!=tid
        assert store.cancel(43,tid2)['state']==ABORTED
        assert store.confirm(42,tid2,terms)['state']==ABORTED
        assert store.confirm(43,tid2,reverse)['state']==ABORTED
        tid3=store.propose(42,43,terms);assert tid3
        store.confirm(42,tid3,terms);store.expire(lambda a,b:False)
        assert store.confirm(43,tid3,reverse)['state']==ABORTED
        store.close()
        store=TradeStore(path)
        service=OregonService(trades=store)
        for uid in (51,52):service.players[uid]=Traveler(7,7,9,900,40,0,b'Player\0\0\0\0',service.clock())
        responses=service.handle(51,2,b'OT\x02\x03'+(52).to_bytes(2,'little')+terms)
        assert len(responses)==2
        tid=int.from_bytes(responses[0][1][4:8],'little');wire=tid.to_bytes(4,'little')
        assert service.handle(53,2,b'OT\x02\x04'+wire+terms)==[]
        assert service.handle(51,2,b'OT\x02\x04'+wire+terms)[0][1][10]==OPEN
        replies=service.handle(52,2,b'OT\x02\x04'+wire+reverse)
        assert len(replies)==2 and all(reply[10]==COMMITTED for _,reply in replies)
        store.close();store=TradeStore(path);service=OregonService(trades=store)
        # No live presence after reconnect: a committed decision still resolves.
        replies=service.handle(51,2,b'OT\x02\x05'+wire)
        assert len(replies)==1 and replies[0][1][10]==COMMITTED
        replies=service.handle(51,2,b'OT\x02\x07'+wire)
        assert replies[0][1][11]&4
        store.close()
        exhausted=TradeStore(Path(d)/'exhausted.db')
        exhausted.db.execute("INSERT INTO sqlite_sequence(name,seq) VALUES('trades',4294967295)")
        try:exhausted.propose(42,43,terms)
        except OverflowError:pass
        else:raise AssertionError('wire transaction ID wrapped')
        assert exhausted.db.execute('SELECT count(*) FROM trades').fetchone()[0]==0
        assert exhausted.db.execute("SELECT seq FROM sqlite_sequence WHERE name='trades'").fetchone()[0]==0xffffffff
        exhausted.close()
        checks=['immutable exact terms; mirrored recipient view','both authenticated participants must confirm',
                'duplicate proposals and confirmations are idempotent','confirmation and commit survive service restart',
                'lost commit reply recovers by transaction ID','cancel cannot roll back a committed exchange',
                'cancel before second confirmation prevents commit','presence expiry aborts only undecided offers',
                'both receipts required before either participant can start a new exchange',
                'transaction ID exhaustion rolls back without wrapping']
    report={'status':'PASS','checks':checks,'scope':'durable server decision engine and service protocol; paired AVR checks are in test_exchange_emulator.py'}
    (ROOT/'tests/results/online_trades_server.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
