#!/usr/bin/env python3
import sqlite3, tempfile
from pathlib import Path
import sys
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from highscore_core import initialize, submit_score, top_scores, configure_board

with tempfile.TemporaryDirectory() as td:
    dbp=str(Path(td)/'accounts.db')
    db=sqlite3.connect(dbp)
    db.executescript("CREATE TABLE users(id INTEGER PRIMARY KEY,status TEXT NOT NULL,display_name TEXT NOT NULL);"
                     "INSERT INTO users VALUES(1,'active','Alice'); INSERT INTO users VALUES(2,'active','Bob');")
    db.close(); initialize(dbp)

    a=submit_score(dbp,'SOLITR01',0,1,12345,now=10); assert not a['duplicate'] and a['rank']==1
    dup=submit_score(dbp,'SOLITR01',0,1,12345,now=11); assert dup['duplicate'] and dup['id']==a['id']
    b=submit_score(dbp,'SOLITR01',0,2,12345,now=12); assert not b['duplicate'] and b['rank']==1
    submit_score(dbp,'SOLITR01',0,1,13000,now=13)
    rows=top_scores(dbp,'SOLITR01',0,10)
    assert [r['score'] for r in rows]==[13000,12345,12345]
    assert [r['rank'] for r in rows]==[1,2,2]
    with sqlite3.connect(dbp) as check:
        assert check.execute("SELECT COUNT(*) FROM highscores WHERE room_rom_id='SOLITR01' AND board_id=0").fetchone()[0]==3

    configure_board(dbp,'SOLITR01',2,sort_order='low',name='Expert Time',unit='ms',now=20)
    submit_score(dbp,'SOLITR01',2,1,65000,now=21)
    submit_score(dbp,'SOLITR01',2,2,61000,now=22)
    submit_score(dbp,'SOLITR01',2,1,60000,now=23)
    low=top_scores(dbp,'SOLITR01',2,10)
    assert [r['score'] for r in low]==[60000,61000,65000]

print('PASS: authenticated high scores, per-user exact duplicate suppression, ties, boards, and low/high sorting')
