#!/usr/bin/env python3
from __future__ import annotations

import math
import sqlite3
import time
from pathlib import Path

DEFAULT_RATING = 1200
DEFAULT_K = 32
MIN_INITIAL_RATING = 100
MAX_INITIAL_RATING = 10000
MIN_K = 1
MAX_K = 128

RESULT_LOSS = 0
RESULT_DRAW = 1
RESULT_WIN = 2
VALID_RESULTS = (RESULT_LOSS, RESULT_DRAW, RESULT_WIN)

SCHEMA = r'''
PRAGMA foreign_keys = ON;
PRAGMA journal_mode = WAL;

CREATE TABLE IF NOT EXISTS elo_game_config (
    room_rom_id TEXT PRIMARY KEY CHECK(length(room_rom_id) = 8),
    enabled INTEGER NOT NULL DEFAULT 1 CHECK(enabled IN (0,1)),
    initial_rating INTEGER NOT NULL DEFAULT 1200 CHECK(initial_rating BETWEEN 100 AND 10000),
    k_factor INTEGER NOT NULL DEFAULT 32 CHECK(k_factor BETWEEN 1 AND 128),
    created_at INTEGER NOT NULL,
    updated_at INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS elo_ratings (
    room_rom_id TEXT NOT NULL CHECK(length(room_rom_id) = 8),
    user_id INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,
    rating INTEGER NOT NULL,
    peak_rating INTEGER NOT NULL,
    games INTEGER NOT NULL DEFAULT 0 CHECK(games >= 0),
    wins INTEGER NOT NULL DEFAULT 0 CHECK(wins >= 0),
    losses INTEGER NOT NULL DEFAULT 0 CHECK(losses >= 0),
    draws INTEGER NOT NULL DEFAULT 0 CHECK(draws >= 0),
    created_at INTEGER NOT NULL,
    updated_at INTEGER NOT NULL,
    PRIMARY KEY(room_rom_id, user_id)
);

CREATE INDEX IF NOT EXISTS elo_ratings_game_rating
    ON elo_ratings(room_rom_id, rating DESC, games DESC, user_id);
CREATE INDEX IF NOT EXISTS elo_ratings_user
    ON elo_ratings(user_id, updated_at DESC);

CREATE TABLE IF NOT EXISTS elo_matches (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    match_key BLOB NOT NULL UNIQUE CHECK(length(match_key) = 8),
    room_rom_id TEXT NOT NULL CHECK(length(room_rom_id) = 8),
    player1_user_id INTEGER NOT NULL REFERENCES users(id) ON DELETE RESTRICT,
    player2_user_id INTEGER NOT NULL REFERENCES users(id) ON DELETE RESTRICT,
    player1_result INTEGER NOT NULL CHECK(player1_result IN (0,1,2)),
    player1_before INTEGER NOT NULL,
    player2_before INTEGER NOT NULL,
    player1_after INTEGER NOT NULL,
    player2_after INTEGER NOT NULL,
    player1_delta INTEGER NOT NULL,
    player2_delta INTEGER NOT NULL,
    k_factor INTEGER NOT NULL,
    created_at INTEGER NOT NULL,
    CHECK(player1_user_id <> player2_user_id)
);

CREATE INDEX IF NOT EXISTS elo_matches_game_created
    ON elo_matches(room_rom_id, created_at DESC, id DESC);
CREATE INDEX IF NOT EXISTS elo_matches_player1
    ON elo_matches(player1_user_id, created_at DESC);
CREATE INDEX IF NOT EXISTS elo_matches_player2
    ON elo_matches(player2_user_id, created_at DESC);
'''


class EloError(Exception):
    pass


class EloDisabled(EloError):
    pass


def connect(database_path: str) -> sqlite3.Connection:
    db = sqlite3.connect(database_path, timeout=5.0)
    db.row_factory = sqlite3.Row
    db.execute("PRAGMA foreign_keys=ON")
    db.execute("PRAGMA busy_timeout=5000")
    return db


def initialize(database_path: str) -> None:
    Path(database_path).parent.mkdir(parents=True, exist_ok=True)
    with connect(database_path) as db:
        db.executescript(SCHEMA)


def expected_score(rating: int, opponent_rating: int) -> float:
    # Clamp the exponent only to avoid pathological float overflow if an admin
    # imports absurd historical values. Normal Elo ranges never reach this.
    exponent = max(-20.0, min(20.0, (opponent_rating - rating) / 400.0))
    return 1.0 / (1.0 + math.pow(10.0, exponent))


def _round_delta(value: float) -> int:
    # Elo examples conventionally round to the nearest integer. Avoid Python's
    # banker rounding so +/-0.5 behaves symmetrically and predictably.
    return int(math.floor(value + 0.5)) if value >= 0.0 else int(math.ceil(value - 0.5))


def rating_delta(rating: int, opponent_rating: int, result: int, k_factor: int) -> int:
    if result not in VALID_RESULTS:
        raise ValueError("invalid Elo result")
    if not MIN_K <= int(k_factor) <= MAX_K:
        raise ValueError("invalid Elo K factor")
    actual = (0.0, 0.5, 1.0)[result]
    return _round_delta(int(k_factor) * (actual - expected_score(int(rating), int(opponent_rating))))


def _game_config(db: sqlite3.Connection, rom_id: str, now: int) -> sqlite3.Row:
    if len(rom_id) != 8 or any(ord(ch) < 32 or ord(ch) > 126 for ch in rom_id):
        raise ValueError("ROM id must be exactly eight printable ASCII bytes")
    db.execute(
        "INSERT OR IGNORE INTO elo_game_config"
        "(room_rom_id,enabled,initial_rating,k_factor,created_at,updated_at) VALUES(?,1,?,?,?,?)",
        (rom_id, DEFAULT_RATING, DEFAULT_K, now, now),
    )
    row = db.execute(
        "SELECT room_rom_id,enabled,initial_rating,k_factor FROM elo_game_config WHERE room_rom_id=?",
        (rom_id,),
    ).fetchone()
    if not row:
        raise EloError("failed to load game Elo configuration")
    return row


def _rating_row(db: sqlite3.Connection, rom_id: str, user_id: int, initial: int, now: int) -> sqlite3.Row:
    db.execute(
        "INSERT OR IGNORE INTO elo_ratings"
        "(room_rom_id,user_id,rating,peak_rating,games,wins,losses,draws,created_at,updated_at) "
        "VALUES(?,?,?,?,0,0,0,0,?,?)",
        (rom_id, user_id, initial, initial, now, now),
    )
    row = db.execute(
        "SELECT * FROM elo_ratings WHERE room_rom_id=? AND user_id=?",
        (rom_id, user_id),
    ).fetchone()
    if not row:
        raise EloError("failed to load player Elo rating")
    return row


def _stored_match(db: sqlite3.Connection, match_key: bytes) -> dict | None:
    row = db.execute("SELECT * FROM elo_matches WHERE match_key=?", (match_key,)).fetchone()
    if not row:
        return None
    return dict(row)


def record_match(
    database_path: str,
    match_key: bytes,
    rom_id: str,
    player1_user_id: int,
    player2_user_id: int,
    player1_result: int,
    *,
    now: int | None = None,
) -> dict:
    if not isinstance(match_key, (bytes, bytearray)) or len(match_key) != 8:
        raise ValueError("match key must contain exactly eight bytes")
    match_key = bytes(match_key)
    if int(player1_user_id) <= 0 or int(player2_user_id) <= 0:
        raise ValueError("rated players must be authenticated users")
    if int(player1_user_id) == int(player2_user_id):
        raise ValueError("self matches cannot be rated")
    if player1_result not in VALID_RESULTS:
        raise ValueError("invalid match result")
    now = int(time.time()) if now is None else int(now)

    initialize(database_path)
    db = connect(database_path)
    try:
        db.execute("BEGIN IMMEDIATE")
        duplicate = _stored_match(db, match_key)
        if duplicate is not None:
            db.rollback()
            duplicate["duplicate"] = True
            return duplicate

        cfg = _game_config(db, rom_id, now)
        if not int(cfg["enabled"]):
            raise EloDisabled(f"Elo is disabled for {rom_id}")
        initial = int(cfg["initial_rating"])
        k_factor = int(cfg["k_factor"])

        # Foreign-key validation also protects this, but explicit lookup gives a
        # useful error and prevents creating orphan rating rows with FK disabled.
        existing = db.execute(
            "SELECT id FROM users WHERE id IN (?,?) AND status='active'",
            (int(player1_user_id), int(player2_user_id)),
        ).fetchall()
        if len(existing) != 2:
            raise EloError("both rated players must be active accounts")

        p1 = _rating_row(db, rom_id, int(player1_user_id), initial, now)
        p2 = _rating_row(db, rom_id, int(player2_user_id), initial, now)
        before1 = int(p1["rating"])
        before2 = int(p2["rating"])
        delta1 = rating_delta(before1, before2, player1_result, k_factor)
        delta2 = -delta1
        after1 = before1 + delta1
        after2 = before2 + delta2

        p2_result = RESULT_DRAW if player1_result == RESULT_DRAW else (
            RESULT_LOSS if player1_result == RESULT_WIN else RESULT_WIN
        )

        def update_player(uid: int, old: sqlite3.Row, after: int, result: int) -> None:
            db.execute(
                "UPDATE elo_ratings SET rating=?,peak_rating=?,games=games+1,"
                "wins=wins+?,losses=losses+?,draws=draws+?,updated_at=? "
                "WHERE room_rom_id=? AND user_id=?",
                (
                    after,
                    max(int(old["peak_rating"]), after),
                    1 if result == RESULT_WIN else 0,
                    1 if result == RESULT_LOSS else 0,
                    1 if result == RESULT_DRAW else 0,
                    now,
                    rom_id,
                    uid,
                ),
            )

        update_player(int(player1_user_id), p1, after1, player1_result)
        update_player(int(player2_user_id), p2, after2, p2_result)
        cur = db.execute(
            "INSERT INTO elo_matches(match_key,room_rom_id,player1_user_id,player2_user_id,"
            "player1_result,player1_before,player2_before,player1_after,player2_after,"
            "player1_delta,player2_delta,k_factor,created_at) VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?)",
            (
                match_key, rom_id, int(player1_user_id), int(player2_user_id), player1_result,
                before1, before2, after1, after2, delta1, delta2, k_factor, now,
            ),
        )
        match_id = int(cur.lastrowid)
        db.commit()
        return {
            "id": match_id,
            "match_key": match_key,
            "room_rom_id": rom_id,
            "player1_user_id": int(player1_user_id),
            "player2_user_id": int(player2_user_id),
            "player1_result": player1_result,
            "player1_before": before1,
            "player2_before": before2,
            "player1_after": after1,
            "player2_after": after2,
            "player1_delta": delta1,
            "player2_delta": delta2,
            "k_factor": k_factor,
            "created_at": now,
            "duplicate": False,
        }
    except Exception:
        db.rollback()
        raise
    finally:
        db.close()


def configure_game(database_path: str, rom_id: str, *, enabled: bool = True,
                   initial_rating: int = DEFAULT_RATING, k_factor: int = DEFAULT_K,
                   now: int | None = None) -> dict:
    initial_rating = int(initial_rating)
    k_factor = int(k_factor)
    if not MIN_INITIAL_RATING <= initial_rating <= MAX_INITIAL_RATING:
        raise ValueError("initial rating must be between 100 and 10000")
    if not MIN_K <= k_factor <= MAX_K:
        raise ValueError("K factor must be between 1 and 128")
    now = int(time.time()) if now is None else int(now)
    initialize(database_path)
    with connect(database_path) as db:
        _game_config(db, rom_id, now)
        db.execute(
            "UPDATE elo_game_config SET enabled=?,initial_rating=?,k_factor=?,updated_at=? WHERE room_rom_id=?",
            (1 if enabled else 0, initial_rating, k_factor, now, rom_id),
        )
        row = db.execute("SELECT * FROM elo_game_config WHERE room_rom_id=?", (rom_id,)).fetchone()
        return dict(row)
