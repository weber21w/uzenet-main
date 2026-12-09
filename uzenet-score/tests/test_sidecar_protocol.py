#!/usr/bin/env python3
from pathlib import Path
import sqlite3
import struct
import sys
import tempfile

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from server import ScoreService
from protocol import *

with tempfile.TemporaryDirectory() as td:
    dbp=str(Path(td)/'accounts.db')
    db=sqlite3.connect(dbp)
    db.execute("CREATE TABLE users(id INTEGER PRIMARY KEY,display_name TEXT,status TEXT)")
    db.executemany("INSERT INTO users VALUES(?,?, 'active')",[(10,'Alpha'),(20,'Beta')])
    db.commit(); db.close()
    svc=ScoreService(dbp)

    match=bytes((SVC_MATCH,))+b'UNIQ0001'+b'GAME0001'+struct.pack('>HHB',10,20,RESULT_WIN)
    replies=svc.handle(0,match)
    assert [uid for uid,_ in replies]==[10,20]
    for uid,p in replies:
        assert p[:2]==bytes((R_RESULT,STATUS_OK)) and len(p)==10
    rating10=struct.unpack('>H',replies[0][1][2:4])[0]
    delta10=struct.unpack('>h',replies[0][1][4:6])[0]
    assert (rating10,delta10)==(1216,16)

    # Replay gets the exact persisted result rather than rating twice.
    replies2=svc.handle(0,match)
    assert replies2==replies

    mine=svc.handle(10,bytes((SVC_SELF,))+b'GAME0001')
    assert mine[0][0]==10 and mine[0][1][:2]==bytes((R_SELF,STATUS_OK))
    assert struct.unpack('>H',mine[0][1][2:4])[0]==1216

    top=svc.handle(10,bytes((SVC_TOP,))+b'GAME0001'+bytes((8,)))
    payload=top[0][1]
    assert payload[:5]==bytes((R_TOP,STATUS_OK,0,0,2))
    assert b'Alpha' in payload and b'Beta' in payload

    unrated=svc.handle(10,bytes((SVC_SELF,))+b'GAME9999')
    assert unrated[0][1]==bytes((R_SELF,STATUS_UNRATED))

    # High-score submission is authenticated by the sidecar envelope UID.
    hs=bytes((SVC_SCORE,))+b'SOLITR01'+bytes((0,))+struct.pack('>I',12345)
    first=svc.handle(10,hs); p=first[0][1]
    assert first[0][0]==10 and p[:3]==bytes((R_SCORE,SCORE_STATUS_OK,0))
    assert struct.unpack('>I',p[3:7])[0]==12345 and struct.unpack('>H',p[7:9])[0]==1
    # Exact same user/game/board/score is idempotent, not another row.
    dup=svc.handle(10,hs)[0][1]
    assert dup[:3]==bytes((R_SCORE,SCORE_STATUS_DUPLICATE,0))
    # A different account may tie the exact same score.
    tie=svc.handle(20,hs)[0][1]
    assert tie[:3]==bytes((R_SCORE,SCORE_STATUS_OK,0))
    htop=svc.handle(10,bytes((SVC_SCORE_TOP,))+b'SOLITR01'+bytes((0,8)))[0][1]
    assert htop[:4]==bytes((R_SCORE_TOP,SCORE_STATUS_OK,0,2))
    assert b'Alpha' in htop and b'Beta' in htop

    # RPC correlation is echoed verbatim and never enters persisted identity.
    correlation=b'RPC00001'
    hs=bytes((SVC_SCORE_RPC,))+correlation+b'JOUST780'+bytes((16,))+struct.pack('>I',123450)
    reply=svc.handle(10,hs)[0][1]
    assert reply==bytes((R_SCORE_RPC,))+correlation+bytes((SCORE_STATUS_OK,16))+struct.pack('>IH',123450,1)
    assert svc.handle(10,hs)[0][1][9]==SCORE_STATUS_DUPLICATE
    tied=svc.handle(20,hs)[0][1];assert tied[9]==SCORE_STATUS_OK and tied[-2:]==b'\0\1'
    top=bytes((SVC_SCORE_TOP_RPC,))+b'RPC00002'+b'JOUST780'+bytes((16,8))
    rows=svc.handle(10,top)[0][1]
    assert rows[:12]==bytes((R_SCORE_TOP_RPC,))+b'RPC00002'+bytes((0,16,2))
    at=12
    for name in (b'Alpha',b'Beta'):
        assert rows[at:at+7]==struct.pack('>HIB',1,123450,len(name))
        assert rows[at+7:at+7+len(name)]==name;at+=7+len(name)
    assert at==len(rows)
    for n in range(len(hs)):assert svc.handle(10,hs[:n])==[]
    assert svc.handle(0,hs)==[]
    assert svc.handle(10,top[:-1]+b'\0')==[]

print('PASS: Elo + authenticated high-score sidecar, duplicate suppression, ties, and top protocol')
