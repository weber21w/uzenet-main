#!/usr/bin/env python3
from __future__ import annotations

import sqlite3
import time
from pathlib import Path

SORT_HIGH = "high"
SORT_LOW = "low"
VALID_SORTS = (SORT_HIGH, SORT_LOW)
DEFAULT_BOARD_NAME = "High Scores"
MAX_BOARD_NAME = 32
MAX_UNIT = 16
MAX_SCORE = 0xFFFFFFFF

SCHEMA = r'''
PRAGMA foreign_keys = ON;
PRAGMA journal_mode = WAL;

CREATE TABLE IF NOT EXISTS highscore_boards (
    room_rom_id TEXT NOT NULL CHECK(length(room_rom_id) = 8),
    board_id INTEGER NOT NULL CHECK(board_id BETWEEN 0 AND 255),
    enabled INTEGER NOT NULL DEFAULT 1 CHECK(enabled IN (0,1)),
    sort_order TEXT NOT NULL DEFAULT 'high' CHECK(sort_order IN ('high','low')),
    name TEXT NOT NULL,
    unit TEXT NOT NULL DEFAULT '',
    created_at INTEGER NOT NULL,
    updated_at INTEGER NOT NULL,
    PRIMARY KEY(room_rom_id, board_id)
);

CREATE TABLE IF NOT EXISTS highscores (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    room_rom_id TEXT NOT NULL CHECK(length(room_rom_id) = 8),
    board_id INTEGER NOT NULL CHECK(board_id BETWEEN 0 AND 255),
    user_id INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,
    score INTEGER NOT NULL CHECK(score BETWEEN 0 AND 4294967295),
    created_at INTEGER NOT NULL,
    UNIQUE(room_rom_id, board_id, user_id, score),
    FOREIGN KEY(room_rom_id, board_id)
        REFERENCES highscore_boards(room_rom_id, board_id) ON DELETE CASCADE
);

CREATE INDEX IF NOT EXISTS highscores_board_score
    ON highscores(room_rom_id, board_id, score, created_at, id);
CREATE INDEX IF NOT EXISTS highscores_user
    ON highscores(user_id, created_at DESC, id DESC);
'''


class HighScoreError(Exception):
    pass


class HighScoreDisabled(HighScoreError):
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


def validate_rom_id(rom_id: str) -> str:
    rom_id = str(rom_id)
    if len(rom_id) != 8 or any(ord(ch) < 32 or ord(ch) > 126 for ch in rom_id):
        raise ValueError("ROM id must be exactly eight printable ASCII bytes")
    return rom_id


def validate_board_id(board_id: int) -> int:
    board_id = int(board_id)
    if not 0 <= board_id <= 255:
        raise ValueError("board id must be 0..255")
    return board_id


def validate_score(score: int) -> int:
    score = int(score)
    if not 0 <= score <= MAX_SCORE:
        raise ValueError("score must be an unsigned 32-bit value")
    return score


def _default_name(board_id: int) -> str:
    return DEFAULT_BOARD_NAME if board_id == 0 else f"Board {board_id}"


def _board_row(db: sqlite3.Connection, rom_id: str, board_id: int, now: int) -> sqlite3.Row:
    db.execute(
        "INSERT OR IGNORE INTO highscore_boards"
        "(room_rom_id,board_id,enabled,sort_order,name,unit,created_at,updated_at) "
        "VALUES(?,?,1,'high',?,'',?,?)",
        (rom_id, board_id, _default_name(board_id), now, now),
    )
    row = db.execute(
        "SELECT * FROM highscore_boards WHERE room_rom_id=? AND board_id=?",
        (rom_id, board_id),
    ).fetchone()
    if not row:
        raise HighScoreError("failed to load high-score board")
    return row


def _rank(db: sqlite3.Connection, rom_id: str, board_id: int, score: int, sort_order: str) -> int:
    op = ">" if sort_order == SORT_HIGH else "<"
    # Equal values share a rank. Distinct scores by the same user are deliberate
    # separate entries, so all strictly better rows count toward the rank.
    return 1 + int(db.execute(
        f"SELECT COUNT(*) FROM highscores WHERE room_rom_id=? AND board_id=? AND score {op} ?",
        (rom_id, board_id, score),
    ).fetchone()[0])


def submit_score(
    database_path: str,
    rom_id: str,
    board_id: int,
    user_id: int,
    score: int,
    *,
    now: int | None = None,
) -> dict:
    rom_id = validate_rom_id(rom_id)
    board_id = validate_board_id(board_id)
    score = validate_score(score)
    user_id = int(user_id)
    if user_id <= 0:
        raise ValueError("high scores require an authenticated user")
    now = int(time.time()) if now is None else int(now)

    initialize(database_path)
    db = connect(database_path)
    try:
        db.execute("BEGIN IMMEDIATE")
        user = db.execute("SELECT id FROM users WHERE id=? AND status='active'", (user_id,)).fetchone()
        if not user:
            raise HighScoreError("high scores require an active account")
        board = _board_row(db, rom_id, board_id, now)
        if not int(board["enabled"]):
            raise HighScoreDisabled(f"high-score board {rom_id}/{board_id} is disabled")

        cur = db.execute(
            "INSERT OR IGNORE INTO highscores(room_rom_id,board_id,user_id,score,created_at) "
            "VALUES(?,?,?,?,?)",
            (rom_id, board_id, user_id, score, now),
        )
        duplicate = cur.rowcount == 0
        row = db.execute(
            "SELECT id,created_at FROM highscores WHERE room_rom_id=? AND board_id=? AND user_id=? AND score=?",
            (rom_id, board_id, user_id, score),
        ).fetchone()
        if not row:
            raise HighScoreError("failed to load stored high score")
        rank = _rank(db, rom_id, board_id, score, str(board["sort_order"]))
        db.commit()
        return {
            "id": int(row["id"]),
            "room_rom_id": rom_id,
            "board_id": board_id,
            "user_id": user_id,
            "score": score,
            "rank": rank,
            "duplicate": duplicate,
            "sort_order": str(board["sort_order"]),
            "created_at": int(row["created_at"]),
        }
    except Exception:
        db.rollback()
        raise
    finally:
        db.close()


def top_scores(database_path: str, rom_id: str, board_id: int, limit: int = 8) -> list[dict]:
    rom_id = validate_rom_id(rom_id)
    board_id = validate_board_id(board_id)
    limit = max(1, min(100, int(limit)))
    initialize(database_path)
    with connect(database_path) as db:
        board = _board_row(db, rom_id, board_id, int(time.time()))
        direction = "DESC" if board["sort_order"] == SORT_HIGH else "ASC"
        rows = db.execute(
            "SELECT s.id,s.user_id,u.display_name AS name,s.score,s.created_at "
            "FROM highscores s JOIN users u ON u.id=s.user_id "
            "WHERE s.room_rom_id=? AND s.board_id=? "
            f"ORDER BY s.score {direction},s.created_at ASC,s.id ASC LIMIT ?",
            (rom_id, board_id, limit),
        ).fetchall()
        result = []
        previous_score = None
        previous_rank = 0
        for index, row in enumerate(rows, start=1):
            score = int(row["score"])
            rank = previous_rank if previous_score == score else index
            result.append({**dict(row), "rank": rank})
            previous_score = score
            previous_rank = rank
        return result


def configure_board(
    database_path: str,
    rom_id: str,
    board_id: int,
    *,
    enabled: bool = True,
    sort_order: str = SORT_HIGH,
    name: str | None = None,
    unit: str = "",
    now: int | None = None,
) -> dict:
    rom_id = validate_rom_id(rom_id)
    board_id = validate_board_id(board_id)
    sort_order = str(sort_order).lower()
    if sort_order not in VALID_SORTS:
        raise ValueError("sort order must be 'high' or 'low'")
    name = _default_name(board_id) if name is None else str(name).strip()
    unit = str(unit).strip()
    if not name or len(name) > MAX_BOARD_NAME:
        raise ValueError(f"board name must contain 1..{MAX_BOARD_NAME} characters")
    if len(unit) > MAX_UNIT:
        raise ValueError(f"board unit must contain at most {MAX_UNIT} characters")
    now = int(time.time()) if now is None else int(now)
    initialize(database_path)
    with connect(database_path) as db:
        db.execute(
            "INSERT INTO highscore_boards(room_rom_id,board_id,enabled,sort_order,name,unit,created_at,updated_at) "
            "VALUES(?,?,?,?,?,?,?,?) ON CONFLICT(room_rom_id,board_id) DO UPDATE SET "
            "enabled=excluded.enabled,sort_order=excluded.sort_order,name=excluded.name,unit=excluded.unit,updated_at=excluded.updated_at",
            (rom_id, board_id, 1 if enabled else 0, sort_order, name, unit, now, now),
        )
        row = db.execute(
            "SELECT * FROM highscore_boards WHERE room_rom_id=? AND board_id=?", (rom_id, board_id)
        ).fetchone()
        return dict(row)
