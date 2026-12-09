#!/usr/bin/env python3
from pathlib import Path
import sqlite3
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from elo_core import (initialize, record_match, configure_game, connect,
                      RESULT_WIN, RESULT_LOSS, RESULT_DRAW, rating_delta)

with tempfile.TemporaryDirectory() as td:
    dbp = str(Path(td) / "accounts.db")
    db = sqlite3.connect(dbp)
    db.execute("PRAGMA foreign_keys=ON")
    db.execute("CREATE TABLE users(id INTEGER PRIMARY KEY,display_name TEXT,status TEXT)")
    db.executemany("INSERT INTO users VALUES(?,?, 'active')", [(1,'Alice'),(2,'Bob'),(3,'Carol')])
    db.commit(); db.close()
    initialize(dbp)

    # Equal 1200 players with K=32 move exactly +/-16 on a decisive result.
    a = record_match(dbp, b"MATCH001", "GAME0001", 1, 2, RESULT_WIN, now=100)
    assert (a['player1_before'], a['player2_before']) == (1200,1200)
    assert (a['player1_after'],a['player2_after'],a['player1_delta'],a['player2_delta']) == (1216,1184,16,-16)

    # Idempotence: retrying the same authoritative match key never double-rates.
    again = record_match(dbp, b"MATCH001", "GAME0001", 1, 2, RESULT_WIN, now=101)
    assert again['duplicate'] is True and again['player1_after'] == 1216
    with connect(dbp) as db:
        assert db.execute("SELECT COUNT(*) FROM elo_matches").fetchone()[0] == 1
        assert db.execute("SELECT games FROM elo_ratings WHERE room_rom_id='GAME0001' AND user_id=1").fetchone()[0] == 1

    # Draw is supported and the pair remains zero-sum even when ratings differ.
    draw = record_match(dbp, b"MATCH002", "GAME0001", 1, 2, RESULT_DRAW, now=102)
    assert draw['player1_delta'] == -draw['player2_delta']
    assert draw['player1_delta'] < 0  # higher-rated Alice gives a few points back

    # Ratings are independent per game: Alice enters GAME0002 at its configured seed.
    configure_game(dbp, "GAME0002", initial_rating=1500, k_factor=40, now=103)
    other = record_match(dbp, b"MATCH003", "GAME0002", 1, 3, RESULT_LOSS, now=104)
    assert other['player1_before'] == 1500 and other['player2_before'] == 1500
    assert other['player1_delta'] == -20 and other['player2_delta'] == 20
    with connect(dbp) as db:
        g1 = db.execute("SELECT rating,games,wins,losses,draws FROM elo_ratings WHERE room_rom_id='GAME0001' AND user_id=1").fetchone()
        g2 = db.execute("SELECT rating,games,wins,losses,draws FROM elo_ratings WHERE room_rom_id='GAME0002' AND user_id=1").fetchone()
        assert g1['games'] == 2 and g2['games'] == 1
        assert g1['rating'] != g2['rating']

    # Upsets move more points than expected wins.
    assert rating_delta(1000, 1400, RESULT_WIN, 32) > rating_delta(1400, 1000, RESULT_WIN, 32)

print("PASS: per-game Elo math, W/L/D, configuration, ledger, and idempotence")
