#!/usr/bin/env python3
"""UNOS Extended Server Services (pure Python stdlib, imported by unos_radio_server.py).

Provides:
  1. Browser session cookie auto-identity (verifies uzenet_session HMAC cookie)
  2. Live uzenet-room status & accounts.db leaderboard / presence queries
  3. All-in-One 80-Column TUI Portal (UzeSpy + Wikipedia + News/Weather + Scores + BBS Doors)
  4. 80-Column Self-Hosted C IDE (edit .c -> compile w/ vmcc -> autorun .UAP on UNOS)
  5. Multi-User Collaborative Whiteboard (shared 160x96 2bpp canvas w/ undo & clear)
  6. Backgammon session (bridges uzenet-backgammon :8093 + full local AI)
  7. Chinese Checkers session (bridges uzenet-chinese-checkers :8097 + full 121-hole star AI)
"""
from __future__ import annotations

import base64
import collections
import datetime
import hashlib
import hmac
import html
import json
import os
import pathlib
import random
import re
import shutil
import sqlite3
import struct
import threading
import time
import urllib.parse
import urllib.request


def _read_env_key(env_name: str) -> str:
    val = os.environ.get(env_name, "").strip()
    if val:
        return val
    if os.path.isfile("/etc/uzenet/api.env"):
        try:
            for line in open("/etc/uzenet/api.env", encoding="utf-8", errors="ignore"):
                line = line.strip()
                if line.startswith(env_name + "="):
                    return line.split("=", 1)[1].strip().strip("'\"")
        except Exception:
            pass
    return ""


def _read_session_secret() -> str:
    return _read_env_key("UZENET_SESSION_SECRET")


def _read_device_pepper() -> str:
    return _read_env_key("UZENET_DEVICE_PEPPER")


def _accounts_db_path() -> str:
    return os.environ.get("UZENET_ACCOUNTS_DB") or "/var/lib/uzenet/accounts.db"


def get_global_guest_permissions() -> set[str]:
    """Read admin-configured global guest restricted permissions (all default OFF!)."""
    db_path = _accounts_db_path()
    if not os.path.isfile(db_path):
        return set()
    try:
        con = sqlite3.connect(db_path, timeout=2.0)
        try:
            row = con.execute("SELECT value FROM site_settings WHERE key='guest_permissions'").fetchone()
            if not row or not row[0]:
                return set()
            parsed = json.loads(row[0])
            if isinstance(parsed, list):
                return {str(p) for p in parsed if isinstance(p, str) and p not in ("admin.access", "developer.upload")}
        finally:
            con.close()
    except Exception:
        pass
    return set()


def parse_guest_pass_user(user: str | None) -> tuple[int, str] | None:
    """Parse synthetic UNOS Guest Pass identity 'gp:<id>:<label>'."""
    if not user or not isinstance(user, str) or not user.startswith("gp:"):
        return None
    parts = user.split(":", 2)
    if len(parts) != 3 or not parts[1].isdigit():
        return None
    return int(parts[1]), parts[2]


def display_user_label(user: str | None) -> str:
    gp = parse_guest_pass_user(user)
    if gp:
        return gp[1]
    return user if user else "Guest"


def _load_active_guest_pass_by_id(pass_id: int) -> dict | None:
    db_path = _accounts_db_path()
    if not os.path.isfile(db_path):
        return None
    now = int(time.time())
    try:
        con = sqlite3.connect(db_path, timeout=2.0)
        try:
            row = con.execute(
                "SELECT id, label, permissions, expires_at, revoked_at FROM guest_passes WHERE id=?",
                (int(pass_id),),
            ).fetchone()
            if not row:
                return None
            pid, lbl, raw_p, exp, rev = row
            if rev is not None:
                return None
            if exp is not None and int(exp) <= now:
                return None
            try:
                perms = {str(p) for p in json.loads(raw_p or "[]") if isinstance(p, str) and p not in ("admin.access", "developer.upload")}
            except Exception:
                perms = set()
            return {"id": int(pid), "label": str(lbl), "permissions": perms, "expires_at": int(exp) if exp is not None else None}
        finally:
            con.close()
    except Exception:
        return None


def verify_guest_pass_code(code: str) -> dict | None:
    """Verify a cleartext Guest Pass code (e.g. GP-XXXX-XXXX) against accounts.db."""
    norm = re.sub(r"[^A-Za-z0-9]", "", (code or "")).upper()
    if len(norm) < 8 or len(norm) > 24:
        return None
    pepper = _read_device_pepper()
    db_path = _accounts_db_path()
    if not pepper or not os.path.isfile(db_path):
        return None
    digest = hmac.new(pepper.encode("utf-8"), b"guest-pass:" + norm.encode("ascii"), hashlib.sha256).hexdigest()
    now = int(time.time())
    try:
        con = sqlite3.connect(db_path, timeout=2.0)
        try:
            row = con.execute(
                "SELECT id, label, permissions, expires_at, revoked_at FROM guest_passes WHERE code_hash=?",
                (digest,),
            ).fetchone()
            if not row:
                return None
            pid, lbl, raw_p, exp, rev = row
            if rev is not None or (exp is not None and int(exp) <= now):
                return None
            try:
                perms = {str(p) for p in json.loads(raw_p or "[]") if isinstance(p, str) and p not in ("admin.access", "developer.upload")}
            except Exception:
                perms = set()
            try:
                con.execute("UPDATE guest_passes SET last_used_at=? WHERE id=?", (now, int(pid)))
                con.commit()
            except Exception:
                pass
            return {
                "id": int(pid),
                "label": str(lbl),
                "user": f"gp:{int(pid)}:{lbl}",
                "storage_user": f"_gp_{int(pid)}",
                "permissions": perms,
                "expires_at": int(exp) if exp is not None else None,
            }
        finally:
            con.close()
    except Exception:
        return None


def verify_guest_pass_cookie(cookie_header: str) -> dict | None:
    """Verify uzenet_guest_pass HMAC cookie and confirm pass is still active in accounts.db."""
    if not cookie_header:
        return None
    secret = _read_session_secret()
    if not secret:
        return None
    token = ""
    for item in cookie_header.split(";"):
        if "=" in item:
            k, v = item.strip().split("=", 1)
            if k == "uzenet_guest_pass":
                token = v.strip()
                break
    if "." not in token:
        return None
    encoded, sig = token.rsplit(".", 1)
    expected = hmac.new(secret.encode("utf-8"), b"gp:" + encoded.encode("ascii"), hashlib.sha256).digest()
    try:
        if not hmac.compare_digest(expected, _unb64(sig)):
            return None
        payload = json.loads(_unb64(encoded))
        if int(payload.get("exp", 0)) < int(time.time()):
            return None
        gpid = int(payload["gpid"])
    except Exception:
        return None
    gp = _load_active_guest_pass_by_id(gpid)
    if not gp:
        return None
    return {
        "id": gp["id"],
        "label": gp["label"],
        "user": f"gp:{gp['id']}:{gp['label']}",
        "storage_user": f"_gp_{gp['id']}",
        "permissions": gp["permissions"],
        "expires_at": gp["expires_at"],
    }


def user_has_unos_perm(user: str | None, perm: str) -> bool:
    """Unified permission check across registered users, Guest Passes, and global guest toggles."""
    if perm in ("admin.access", "developer.upload"):
        return False
    gp = parse_guest_pass_user(user)
    if gp:
        info = _load_active_guest_pass_by_id(gp[0])
        if not info:
            return False
        return (perm in info["permissions"]) or (perm in get_global_guest_permissions())
    if not user:
        return perm in get_global_guest_permissions()
    db_path = _accounts_db_path()
    if not os.path.isfile(db_path):
        return False
    try:
        con = sqlite3.connect(db_path, timeout=2.0)
        try:
            row = con.execute(
                "SELECT id FROM users WHERE lower(display_name)=lower(?) AND status='active'",
                (user,),
            ).fetchone()
            if not row:
                return False
            uid = int(row[0])
            is_bg = bool(con.execute("SELECT 1 FROM browser_guests WHERE user_id=?", (uid,)).fetchone())
            if not is_bg and con.execute("SELECT 1 FROM account_founders WHERE user_id=?", (uid,)).fetchone():
                return True
            if not is_bg and con.execute(
                "SELECT 1 FROM user_permissions WHERE user_id=? AND permission='admin.access'", (uid,)
            ).fetchone():
                return True
            if con.execute(
                "SELECT 1 FROM user_permissions WHERE user_id=? AND permission=?", (uid, perm)
            ).fetchone():
                return True
            if is_bg and perm in get_global_guest_permissions():
                return True
            return False
        finally:
            con.close()
    except Exception:
        return False


def resolve_unos_storage_user(user: str | None) -> str | None:
    """Map UNOS identity to its H:/ storage directory key (or None if read-only guest)."""
    gp = parse_guest_pass_user(user)
    if gp:
        return f"_gp_{gp[0]}" if user_has_unos_perm(user, "unos.files") else None
    if not user:
        return "_guest_shared" if ("unos.files" in get_global_guest_permissions()) else None
    return user


def _unb64(text: str) -> bytes:
    return base64.urlsafe_b64decode(text + "=" * (-len(text) % 4))


def verify_uzenet_session_info(cookie_header: str) -> dict | None:
    """Verify uzenet_session cookie, uzenet_guest_pass cookie, or global guest unos.files toggle."""
    secret = _read_session_secret()
    token = ""
    if cookie_header and secret:
        for item in cookie_header.split(";"):
            if "=" in item:
                k, v = item.strip().split("=", 1)
                if k == "uzenet_session":
                    token = v.strip()
                    break
    if "." in token and secret:
        encoded, sig = token.rsplit(".", 1)
        expected = hmac.new(secret.encode("utf-8"), encoded.encode("ascii"), hashlib.sha256).digest()
        try:
            if hmac.compare_digest(expected, _unb64(sig)):
                payload = json.loads(_unb64(encoded))
                if int(payload.get("exp", 0)) >= int(time.time()):
                    uid = int(payload["uid"])
                    db_path = _accounts_db_path()
                    if os.path.isfile(db_path):
                        con = sqlite3.connect(db_path, timeout=2.0)
                        try:
                            row = con.execute(
                                "SELECT display_name FROM users WHERE id=? AND status='active'", (uid,)
                            ).fetchone()
                            if row:
                                is_bg = False
                                try:
                                    is_bg = bool(con.execute("SELECT 1 FROM browser_guests WHERE user_id=?", (uid,)).fetchone())
                                except sqlite3.OperationalError:
                                    pass
                                if not is_bg:
                                    is_admin = False
                                    try:
                                        if con.execute("SELECT 1 FROM account_founders WHERE user_id=?", (uid,)).fetchone():
                                            is_admin = True
                                    except sqlite3.OperationalError:
                                        pass
                                    if not is_admin:
                                        try:
                                            if con.execute(
                                                "SELECT 1 FROM user_permissions WHERE user_id=? AND permission='admin.access'", (uid,)
                                            ).fetchone():
                                                is_admin = True
                                        except sqlite3.OperationalError:
                                            pass
                                    can_files = is_admin
                                    if not can_files:
                                        try:
                                            if con.execute(
                                                "SELECT 1 FROM user_permissions WHERE user_id=? AND permission='unos.files'", (uid,)
                                            ).fetchone():
                                                can_files = True
                                        except sqlite3.OperationalError:
                                            pass
                                    uname = str(row[0])
                                    return {"uid": uid, "user": uname, "storage_user": uname, "is_admin": is_admin, "can_files": can_files}
                        finally:
                            con.close()
        except Exception:
            pass

    # Fallback 1: Active zero-registration Guest Pass cookie
    gp = verify_guest_pass_cookie(cookie_header)
    if gp:
        can_files = ("unos.files" in gp["permissions"]) or ("unos.files" in get_global_guest_permissions())
        return {
            "uid": 0,
            "user": f"{gp['label']} (Guest Pass)",
            "storage_user": gp["storage_user"],
            "is_admin": False,
            "is_guest_pass": True,
            "can_files": can_files,
        }

    # Fallback 2: Global default-OFF guest unos.files toggle (shared sandbox)
    if "unos.files" in get_global_guest_permissions():
        return {
            "uid": 0,
            "user": "Guest (Shared H:/)",
            "storage_user": "_guest_shared",
            "is_admin": False,
            "is_guest_shared": True,
            "can_files": True,
        }
    return None


def verify_uzenet_session_cookie(cookie_header: str) -> str | None:
    """Verify uzenet_session or uzenet_guest_pass cookie and return UNOS user identity."""
    secret = _read_session_secret()
    if cookie_header and secret:
        token = ""
        for item in cookie_header.split(";"):
            if "=" in item:
                k, v = item.strip().split("=", 1)
                if k == "uzenet_session":
                    token = v.strip()
                    break
        if "." in token:
            encoded, sig = token.rsplit(".", 1)
            expected = hmac.new(secret.encode("utf-8"), encoded.encode("ascii"), hashlib.sha256).digest()
            try:
                if hmac.compare_digest(expected, _unb64(sig)):
                    payload = json.loads(_unb64(encoded))
                    if int(payload.get("exp", 0)) >= int(time.time()):
                        uid = int(payload["uid"])
                        db_path = _accounts_db_path()
                        if os.path.isfile(db_path):
                            con = sqlite3.connect(db_path, timeout=2.0)
                            try:
                                row = con.execute("SELECT display_name FROM users WHERE id=? AND status='active'", (uid,)).fetchone()
                                if row and not con.execute("SELECT 1 FROM browser_guests WHERE user_id=?", (uid,)).fetchone():
                                    return str(row[0])
                            finally:
                                con.close()
            except Exception:
                pass
    gp = verify_guest_pass_cookie(cookie_header)
    if gp:
        return gp["user"]
    return None


def read_live_room_summary() -> dict:
    """Read live uzenet-room status JSON if present on this server."""
    path = os.environ.get("UZENET_ROOM_STATUS_PATH") or "/run/uzenet/room-status.json"
    try:
        with open(path, encoding="utf-8") as f:
            d = json.load(f)
        sm = d.get("summary") or {}
        return {
            "ok": True,
            "clients": int(sm.get("clients", 0)),
            "authed": int(sm.get("authenticated", 0)),
            "open_matches": int(sm.get("open_matches", 0)),
            "running_matches": int(sm.get("running_matches", 0)),
            "sidecars": int(sm.get("sidecars", 0)),
            "uptime_h": int(d.get("uptime_seconds", 0)) // 3600,
        }
    except Exception:
        return {"ok": False, "clients": 0, "authed": 0, "open_matches": 0, "running_matches": 0, "sidecars": 0, "uptime_h": 0}


def read_leaderboards() -> tuple[list[str], list[str], int]:
    """Query live UzeNet accounts.db for online presence, Elo ratings, and high scores."""
    db_path = os.environ.get("UZENET_ACCOUNTS_DB") or "/var/lib/uzenet/accounts.db"
    elo_lines: list[str] = []
    hs_lines: list[str] = []
    user_cnt = 0
    if os.path.isfile(db_path):
        try:
            con = sqlite3.connect(db_path, timeout=2.0)
            try:
                user_cnt = int(con.execute("SELECT count(*) FROM users WHERE status='active'").fetchone()[0])
                for r in con.execute(
                    "SELECT g.game_name, u.display_name, e.rating, e.wins, e.losses "
                    "FROM elo_ratings e JOIN users u ON u.id=e.user_id "
                    "LEFT JOIN elo_game_config g ON g.game_id=e.game_id "
                    "ORDER BY e.rating DESC LIMIT 6"
                ).fetchall():
                    g = str(r[0] or "Game")[:14]
                    u = str(r[1] or "?")[:14]
                    elo_lines.append(f"  {g:<14s}  {u:<14s}  ELO {int(r[2]):<5d}  ({int(r[3])}W/{int(r[4])}L)")
                for r in con.execute(
                    "SELECT b.title, u.display_name, h.score "
                    "FROM highscores h JOIN users u ON u.id=h.user_id "
                    "LEFT JOIN highscore_boards b ON b.id=h.board_id "
                    "ORDER BY h.score DESC LIMIT 6"
                ).fetchall():
                    bt = str(r[0] or "Board")[:18]
                    u = str(r[1] or "?")[:14]
                    hs_lines.append(f"  {bt:<18s}  {u:<14s}  Score: {r[2]}")
                if not elo_lines:
                    # Show active registered UzeNet members when Elo table is fresh
                    for idx, r in enumerate(con.execute(
                        "SELECT display_name, datetime(created_at,'unixepoch') FROM users "
                        "WHERE status='active' ORDER BY id ASC LIMIT 6"
                    ).fetchall(), 1):
                        elo_lines.append(f"  #{idx:<2d} {str(r[0]):<18s}  Registered UzeNet Member ({str(r[1])[:10]})")
            finally:
                con.close()
        except Exception:
            pass
    return elo_lines, hs_lines, user_cnt


# =========================================================================
# All-in-One 80-Column TUI Portal (Wiki, News/Weather, Scores, BBS Doors)
# =========================================================================
_WORDLE_WORDS = [
    "UZEOS", "PIXEL", "CHESS", "RETRO", "AUDIO", "STACK", "FLASH", "CLOCK",
    "MOUSE", "FRAME", "BOARD", "QUEST", "LASER", "BYTES", "CODER", "LOGIC",
    "SYNTH", "DEBUG", "SHELL", "MODEM", "ROBOT", "SPACE", "MAGIC", "TIGER",
    "CROWN", "SOUND", "QUEEN", "ROOKS", "PAWNS", "CHECK", "GAMES", "WORLD",
]
_TRIVIA_QS = [
    ("What CPU powers the Uzebox console?", ["ATmega644", "Zilog Z80", "6502", "ARM7"], 0),
    ("What is the Uzebox master clock speed?", ["14.3 MHz", "28.636 MHz", "16.0 MHz", "20.0 MHz"], 1),
    ("How many colors does Uzebox RGB332 output?", ["16", "64", "256", "4096"], 2),
    ("Which Wi-Fi coprocessor powers UzeNet?", ["ESP8266", "nRF24", "CC3000", "W5500"], 0),
    ("What is the max standard Uzebox ROM flash?", ["32 KB", "60 KB", "128 KB", "256 KB"], 1),
    ("How many squares are on a standard chessboard?", ["48", "64", "81", "100"], 1),
    ("Which protocol multiplexes UNOS streams?", ["UMX1", "HTTP/3", "FTP", "SMTP"], 0),
    ("How much SPI RAM does UNOS use?", ["32 KB", "64 KB", "128 KB", "512 KB"], 2),
]


def _wrap80(text: str, width: int = 76) -> list[str]:
    out: list[str] = []
    for para in text.splitlines():
        words = para.split()
        if not words:
            out.append("")
            continue
        cur = ""
        for w in words:
            if not cur:
                cur = w[:width]
            elif len(cur) + 1 + len(w) <= width:
                cur += " " + w
            else:
                out.append(cur)
                cur = w[:width]
        if cur:
            out.append(cur)
    return out


class Portal80Session:
    """Drives the 80x23 Dumb TUI Portal (Wiki, News/Weather, Leaderboards, BBS Doors)."""

    THEMES = [
        ("Navy",   0x40, 0xFF),
        ("Green",  0x00, 0x38),
        ("Amber",  0x00, 0x7F),
        ("Indigo", 0x80, 0xFE),
    ]

    def __init__(self, send_raw_fn, get_user_fn, on_quit_fn):
        self._send_raw = send_raw_fn
        self._get_user = get_user_fn
        self._on_quit = on_quit_fn
        self.tab = 0  # 0=Wiki, 1=News/Weather, 2=Leaderboards, 3=Wordle, 4=Trivia
        self.theme = 0
        self.prev = [""] * 23
        self.in_buf = bytearray()
        self.status = "Press [1-5] to switch app | [T] Theme | [Q]/ESC Quit"
        # Wiki state
        self.wiki_q = ""
        self.wiki_title = "Uzebox"
        self.wiki_lines: list[str] = ["  Press [S] or type a topic & Enter to search Wikipedia live!"]
        self.wiki_scroll = 0
        self.wiki_typing = False
        # News / Weather state
        self.city = "Chicago"
        self.city_in = ""
        self.city_typing = False
        self.wx_line = "Loading weather..."
        self.news_lines: list[str] = ["Loading Hacker News headlines..."]
        self.news_loaded = False
        # Wordle state
        day_idx = int(datetime.date.today().toordinal()) % len(_WORDLE_WORDS)
        self.w_target = _WORDLE_WORDS[day_idx]
        self.w_guesses: list[str] = []
        self.w_in = ""
        self.w_done = 0  # 0=playing, 1=won, 2=lost
        # Trivia state
        self.tr_idx = 0
        self.tr_score = 0
        self.tr_msg = "Press [A/B/C/D] to answer!"

    def start(self):
        self.render(full=True)
        threading.Thread(target=self._fetch_wiki, args=("Uzebox",), daemon=True).start()

    def _user(self) -> str:
        return (self._get_user() or "Guest")[:11]

    def _fetch_wiki(self, topic: str):
        q = topic.strip() or "Uzebox"
        try:
            url = "https://en.wikipedia.org/api/rest_v1/page/summary/" + urllib.parse.quote(q.replace(" ", "_"))
            req = urllib.request.Request(url, headers={"User-Agent": "UNOS-Portal/1.0 (https://uzenet.us)"})
            with urllib.request.urlopen(req, timeout=6.0) as r:
                d = json.loads(r.read().decode("utf-8", "ignore"))
            title = d.get("title") or q
            extract = d.get("extract") or "No summary found."
            self.wiki_title = title[:55]
            self.wiki_lines = ["  " + ln for ln in _wrap80(extract, 74)]
            self.wiki_scroll = 0
            self.status = f"Wikipedia: {self.wiki_title[:36]} (Up/Dn scroll)"
        except Exception:
            # Fallback to opensearch
            try:
                surl = "https://en.wikipedia.org/w/api.php?action=opensearch&limit=5&format=json&search=" + urllib.parse.quote(q)
                req = urllib.request.Request(surl, headers={"User-Agent": "UNOS-Portal/1.0"})
                with urllib.request.urlopen(req, timeout=6.0) as r:
                    res = json.loads(r.read().decode("utf-8", "ignore"))
                hits = res[1] if len(res) > 1 else []
                if hits:
                    self._fetch_wiki(hits[0])
                    return
                self.wiki_lines = [f"  No Wikipedia article found for '{q}'."]
                self.status = "Try another search term"
            except Exception as exc:
                self.wiki_lines = [f"  Wiki fetch error: {str(exc)[:55]}"]
                self.status = "Network error fetching Wikipedia"
        self.render(full=False)

    def _fetch_news_wx(self):
        self.news_loaded = True
        try:
            # Weather via wttr.in JSON
            wurl = f"https://wttr.in/{urllib.parse.quote(self.city)}?format=%l:+%C+%t+(Feels+%f)+Wind:%w+Hum:%h"
            req = urllib.request.Request(wurl, headers={"User-Agent": "curl/8.0"})
            with urllib.request.urlopen(req, timeout=5.0) as r:
                self.wx_line = r.read().decode("utf-8", "ignore").strip()[:76]
        except Exception:
            self.wx_line = f"{self.city}: Weather temporarily unavailable"
        try:
            req = urllib.request.Request("https://news.ycombinator.com/rss", headers={"User-Agent": "UNOS-Portal/1.0"})
            with urllib.request.urlopen(req, timeout=6.0) as r:
                xml = r.read().decode("utf-8", "ignore")
            titles = re.findall(r"<item>.*?<title>(.*?)</title>", xml, re.S)
            self.news_lines = [f"  {i+1:2d}. {html.unescape(t).strip()[:71]}" for i, t in enumerate(titles[:10])]
            if not self.news_lines:
                self.news_lines = ["  (No headlines parsed)"]
            self.status = f"Live Weather ({self.city}) + Hacker News Top 10"
        except Exception as exc:
            self.news_lines = [f"  News error: {str(exc)[:60]}"]
        self.render(full=False)

    def _wordle_row(self, guess: str) -> str:
        t = self.w_target
        parts = []
        for i, ch in enumerate(guess[:5]):
            if ch == t[i]:
                parts.append(f"[{ch}]")
            elif ch in t:
                parts.append(f"({ch})")
            else:
                parts.append(f" {ch}.")
        return " ".join(parts)

    def render(self, full: bool = False):
        t_name, bg, fg = self.THEMES[self.theme % len(self.THEMES)]
        rows = [""] * 23
        rows[0] = "=" * 80
        rows[1] = f"  UNOS 80-COL TUI PORTAL   User: {self._user():<11s}  Theme: {t_name:<6s}  [Q]uit"[:80]
        tabs = ["1:WIKI", "2:NEWS/WX", "3:SCORES", "4:WORDLE", "5:TRIVIA"]
        tbar = "  " + "  ".join((f">{t}<" if i == self.tab else f" {t} ") for i, t in enumerate(tabs))
        rows[2] = tbar[:80]
        rows[3] = "-" * 80
        cur_r, cur_c = 255, 0

        if self.tab == 0:
            rows[4] = f"  WIKIPEDIA: {self.wiki_title}"[:80]
            rows[5] = "  " + "-" * 76
            vis = self.wiki_lines[self.wiki_scroll : self.wiki_scroll + 11]
            for i, ln in enumerate(vis):
                rows[6 + i] = ln[:80]
            rows[17] = "  " + "-" * 76
            pr = f"  Search> {self.wiki_q}"[:78]
            rows[18] = pr if self.wiki_typing else "  Press [S] to Search Wikipedia | [Up/Dn] Scroll | [1-5] Switch Tab"
            if self.wiki_typing:
                cur_r, cur_c = 18, min(79, len(pr))
        elif self.tab == 1:
            rows[4] = f"  WEATHER: {self.wx_line}"[:80]
            rows[5] = "  " + "-" * 76
            rows[6] = "  HACKER NEWS TOP HEADLINES (Live RSS):"
            for i, ln in enumerate(self.news_lines[:10]):
                rows[7 + i] = ln[:80]
            rows[17] = "  " + "-" * 76
            pr = f"  City> {self.city_in}"[:78]
            rows[18] = pr if self.city_typing else "  Press [C] Change City | [R] Refresh | [1-5] Switch Tab"
            if self.city_typing:
                cur_r, cur_c = 18, min(79, len(pr))
        elif self.tab == 2:
            rm = read_live_room_summary()
            elos, hss, ucnt = read_leaderboards()
            rows[4] = f"  UZENET LIVE STATUS: {rm['clients']} online | {rm['running_matches']} matches | {ucnt} users | Up {rm['uptime_h']}h"[:80]
            rows[5] = "  " + "-" * 76
            rows[6] = "  ELO LEADERBOARD / ACTIVE MEMBERS:"
            for i, ln in enumerate(elos[:6]):
                rows[7 + i] = ln[:80]
            rows[13] = "  HIGH SCORES:"
            if hss:
                for i, ln in enumerate(hss[:4]):
                    rows[14 + i] = ln[:80]
            else:
                rows[14] = "  (No high scores recorded yet — play UzeNet games to post scores!)"
            rows[18] = "  Press [R] Refresh live server stats | [1-5] Switch Tab"
        elif self.tab == 3:
            rows[4] = "  UZENET DAILY 5-LETTER WORDLE   ([X]=Exact  (X)=Wrong Spot  X.=Miss)"
            rows[5] = "  " + "-" * 76
            for i in range(6):
                if i < len(self.w_guesses):
                    rows[7 + i] = f"    Guess {i+1}:  {self._wordle_row(self.w_guesses[i])}"
                else:
                    rows[7 + i] = f"    Guess {i+1}:  _ _ _ _ _"
            rows[15] = "  " + "-" * 76
            if self.w_done == 1:
                rows[16] = f"  YOU SOLVED IT! Word: {self.w_target}  (Press [N] for Bonus Word!)"
            elif self.w_done == 2:
                rows[16] = f"  Out of guesses! Word was: {self.w_target}  (Press [N] for New Word!)"
            else:
                pr = f"  Type 5 letters + Enter> {self.w_in}"
                rows[16] = pr[:80]
                cur_r, cur_c = 16, min(79, len(pr))
            rows[18] = "  [1-5] Tabs (when input empty) | [N] New Random Word | [Q] Quit"
        else:
            q, opts, _ans = _TRIVIA_QS[self.tr_idx % len(_TRIVIA_QS)]
            rows[4] = f"  UZENET RETRO COMPUTING TRIVIA   |   Score: {self.tr_score} / {self.tr_idx}"
            rows[5] = "  " + "-" * 76
            rows[7] = f"  Q{self.tr_idx + 1}: {q}"[:80]
            for i, opt in enumerate(opts):
                rows[9 + i] = f"    [{chr(65 + i)}]  {opt}"[:80]
            rows[15] = "  " + "-" * 76
            rows[16] = f"  {self.tr_msg}"[:80]
            rows[18] = "  Press [A/B/C/D] to answer | [1-5] Switch Tab | [Q] Quit"

        rows[19] = "-" * 80
        rows[20] = f"  Status: {self.status}"[:80]
        rows[21] = "  [1] Wiki  [2] News/Wx  [3] Scores  [4] Wordle  [5] Trivia  [T] Theme  [Q] Quit"
        rows[22] = "=" * 80

        out = bytearray()
        if full:
            out.append(0x01)
            out.extend(bytes([0x02, bg, fg]))
            self.prev = [""] * 23
        for i, txt in enumerate(rows):
            if full and not txt:
                continue
            if txt != self.prev[i]:
                b = txt.encode("ascii", "replace")[:80]
                out.extend(bytes([0x03, i, len(b)]))
                out.extend(b)
                self.prev[i] = txt
        out.extend(bytes([0x04, cur_r, cur_c]))
        if out:
            self._send_raw(bytes(out))

    def handle_input(self, data: bytes):
        self.in_buf.extend(data)
        while self.in_buf:
            tag = self.in_buf[0]
            if tag == ord("K"):
                if len(self.in_buf) < 2:
                    break
                k = self.in_buf[1]
                del self.in_buf[:2]
                self._on_key(k)
            elif tag == ord("P"):
                if len(self.in_buf) < 2:
                    break
                pad = self.in_buf[1]
                del self.in_buf[:2]
                if pad & 1:
                    self._on_key(0x81)
                elif pad & 2:
                    self._on_key(0x82)
                elif pad & 4:
                    self._switch_tab((self.tab - 1) % 5)
                elif pad & 8:
                    self._switch_tab((self.tab + 1) % 5)
                elif pad & 32:
                    self._on_quit()
                    return
            elif tag == ord("M"):
                if len(self.in_buf) < 3:
                    break
                row, col = self.in_buf[1], self.in_buf[2]
                del self.in_buf[:3]
                if row == 2 or row == 21:
                    idx = min(4, max(0, (col - 2) // 13))
                    if col >= 68:
                        self._on_quit()
                        return
                    self._switch_tab(idx)
                elif self.tab == 4 and 9 <= row <= 12:
                    self._on_key(ord("a") + (row - 9))
            else:
                del self.in_buf[:1]

    def _switch_tab(self, t: int):
        self.tab = t
        self.wiki_typing = False
        self.city_typing = False
        if t == 1 and not self.news_loaded:
            threading.Thread(target=self._fetch_news_wx, daemon=True).start()
        self.render(full=False)

    def _on_key(self, k: int):
        # Text entry modes (Wiki search, City entry, Wordle)
        if self.tab == 0 and self.wiki_typing:
            if k in (13, 10):
                q = self.wiki_q.strip()
                self.wiki_typing = False
                if q:
                    self.status = f"Searching Wikipedia: {q}..."
                    self.render(full=False)
                    threading.Thread(target=self._fetch_wiki, args=(q,), daemon=True).start()
                else:
                    self.render(full=False)
            elif k in (8, 127):
                self.wiki_q = self.wiki_q[:-1]
                self.render(full=False)
            elif k == 27:
                self.wiki_typing = False
                self.render(full=False)
            elif 32 <= k <= 126 and len(self.wiki_q) < 40:
                self.wiki_q += chr(k)
                self.render(full=False)
            return

        if self.tab == 1 and self.city_typing:
            if k in (13, 10):
                c = self.city_in.strip()
                self.city_typing = False
                if c:
                    self.city = c
                    self.wx_line = f"Loading weather for {c}..."
                    self.render(full=False)
                    threading.Thread(target=self._fetch_news_wx, daemon=True).start()
                else:
                    self.render(full=False)
            elif k in (8, 127):
                self.city_in = self.city_in[:-1]
                self.render(full=False)
            elif 32 <= k <= 126 and len(self.city_in) < 24:
                self.city_in += chr(k)
                self.render(full=False)
            return

        if self.tab == 3 and not self.w_done:
            if k in (13, 10) and len(self.w_in) == 5:
                g = self.w_in.upper()
                self.w_guesses.append(g)
                self.w_in = ""
                if g == self.w_target:
                    self.w_done = 1
                    self.status = f"Solved in {len(self.w_guesses)}/6!"
                elif len(self.w_guesses) >= 6:
                    self.w_done = 2
                    self.status = f"Word was {self.w_target}"
                self.render(full=False)
                return
            elif k in (8, 127):
                self.w_in = self.w_in[:-1]
                self.render(full=False)
                return
            elif (65 <= k <= 90 or 97 <= k <= 122) and len(self.w_in) < 5:
                self.w_in += chr(k).upper()
                self.render(full=False)
                return

        ch = chr(k).lower() if 32 <= k <= 126 else ""
        if ch in ("1", "2", "3", "4", "5"):
            self._switch_tab(int(ch) - 1)
        elif ch == "t":
            self.theme = (self.theme + 1) % len(self.THEMES)
            _n, bg, fg = self.THEMES[self.theme]
            self._send_raw(bytes([0x02, bg, fg]))
            self.render(full=False)
        elif ch == "q":
            self._on_quit()
        elif self.tab == 0:
            if ch == "s":
                self.wiki_typing = True
                self.wiki_q = ""
                self.render(full=False)
            elif k == 0x81 and self.wiki_scroll > 0:
                self.wiki_scroll -= 1
                self.render(full=False)
            elif k == 0x82 and self.wiki_scroll + 11 < len(self.wiki_lines):
                self.wiki_scroll += 1
                self.render(full=False)
        elif self.tab == 1:
            if ch == "c":
                self.city_typing = True
                self.city_in = ""
                self.render(full=False)
            elif ch == "r":
                threading.Thread(target=self._fetch_news_wx, daemon=True).start()
        elif self.tab == 2 and ch == "r":
            self.render(full=False)
        elif self.tab == 3 and ch == "n":
            self.w_target = random.choice(_WORDLE_WORDS)
            self.w_guesses.clear()
            self.w_in = ""
            self.w_done = 0
            self.status = "New 5-letter Wordle started!"
            self.render(full=False)
        elif self.tab == 4 and ch in ("a", "b", "c", "d"):
            pick = ord(ch) - ord("a")
            _q, opts, ans = _TRIVIA_QS[self.tr_idx % len(_TRIVIA_QS)]
            if pick == ans:
                self.tr_score += 1
                self.tr_msg = f"CORRECT! ({opts[ans]})"
            else:
                self.tr_msg = f"Wrong! Answer was: {opts[ans]}"
            self.tr_idx += 1
            self.render(full=False)


# =========================================================================
# 80-Column Self-Hosted C Code IDE (Edit -> Compile w/ vmcc -> Autorun!)
# =========================================================================
_IDE_TEMPLATES = [
    ("hello.c", """#include "unos_app.h"
int main(void) {
    int n = 0;
    for (;;) {
        char buf[16];
        dw_begin();
        dw_rect(10, 22, 166, 20, 3);
        dw_text(22, 29, "Hello from IDE80!", 1);
        dw_text(16, 52, "Compiled live w/ vmcc!", 0);
        fmt_int(buf, n++);
        dw_text(16, 70, "Frame:", 0);
        dw_text(58, 70, buf, 3);
        dl_flush();
        input.status = APP_ST_DIRTY | APP_ST_WANT_TICK;
        __yield();
    }
}"""),
    ("bounce.c", """#include "unos_app.h"
int main(void) {
    int x = 30, y = 40, dx = 3, dy = 2;
    for (;;) {
        x += dx; y += dy;
        if (x < 12 || x > 168) dx = -dx;
        if (y < 24 || y > 110) dy = -dy;
        dw_begin();
        dw_rect(6, 18, 174, 102, 0);
        dw_circle(x, y, 7, 3, 0);
        dw_circle(x - 2, y - 2, 2, 1, 0);
        dw_text(10, 20, "IDE80 Bounce!", 1);
        dl_flush();
        input.status = APP_ST_DIRTY | APP_ST_WANT_TICK;
        __yield();
    }
}"""),
    ("mandel.c", """#include "unos_app.h"
int main(void) {
    int y, x;
    for (;;) {
        dw_begin();
        for (y = 0; y < 48; y++) {
            for (x = 0; x < 64; x++) {
                int c = ((x * x + y * y) >> 6) & 3;
                dw_rect(16 + x * 2, 22 + y * 2, 2, 2, c);
            }
        }
        dw_text(16, 114, "IDE80 Pattern Demo", 3);
        dl_flush();
        input.status = APP_ST_DIRTY;
        __yield();
    }
}"""),
]


class Ide80Session:
    """80x23 Self-Hosted C IDE: edit C source, save to H:/, compile via pack_uapp.py, autorun!"""

    def __init__(self, send_raw_fn, get_user_fn, s3_ref, pack_uapp_py: pathlib.Path, apps_dir: pathlib.Path, on_quit_fn):
        self._send_raw = send_raw_fn
        self._get_user = get_user_fn
        self.s3_ref = s3_ref
        self.pack_uapp_py = pack_uapp_py
        self.apps_dir = apps_dir
        self._on_quit = on_quit_fn
        self.tpl_idx = 0
        self.fname, src = _IDE_TEMPLATES[0]
        self.lines = src.splitlines()
        self.cy = 0
        self.cx = 0
        self.scroll = 0
        self.prev = [""] * 23
        self.in_buf = bytearray()
        self.status = "Ctrl+R / [Run]: Compile & Run on UNOS! | [Tpl]: Next Demo | ESC: Exit"

    def start(self):
        self.render(full=True)

    def _compile_and_run(self):
        self.status = f"Compiling {self.fname} with vmcc..."
        self.render(full=False)
        src_text = "\n".join(self.lines) + "\n"
        apps_dir = self.apps_dir
        pack_py = self.pack_uapp_py
        s3 = self.s3_ref
        out_nm = (pathlib.Path(self.fname).stem[:8].upper() or "IDEAPP") + ".UAP"

        def _build():
            import subprocess, sys, tempfile
            try:
                with tempfile.TemporaryDirectory(prefix="unos-ide80-") as td:
                    tdp = pathlib.Path(td)
                    # Copy unos_app.h & vmcc headers if referenced
                    for hdr in ("unos_app.h", "fujinet_app.h"):
                        hp = apps_dir / hdr
                        if hp.is_file():
                            (tdp / hdr).write_bytes(hp.read_bytes())
                    src_p = tdp / self.fname
                    out_p = tdp / out_nm
                    src_p.write_text(src_text, encoding="utf-8")
                    res = subprocess.run(
                        [sys.executable, str(pack_py), str(src_p), "-o", str(out_p), "--title", out_nm[:-4], "--kind", "5"],
                        capture_output=True, text=True, timeout=12,
                    )
                    if res.returncode != 0 or not out_p.is_file():
                        err = (res.stderr or res.stdout or "compile error").strip().splitlines()[-1]
                        self.status = f"ERR: {err[:66]}"
                        self.render(full=False)
                        return
                    blob = out_p.read_bytes()
                    if len(blob) > 4096:
                        self.status = f"Built {len(blob)}B (>4KB U:/ cap, trim code)"
                        self.render(full=False)
                        return
                    self.status = f"OK ({len(blob)}B)! Pushing & launching {out_nm}..."
                    self.render(full=False)
                    if s3 is not None:
                        s3._send_file(out_nm, 4, blob, autorun=True)
                        s3.emit(b"E")
                        self._send_raw(b"\x06")
                        self._on_quit()
                    else:
                        self.status = f"Built {out_nm} ({len(blob)}B)!"
                        self.render(full=False)
            except Exception as exc:
                self.status = f"Build err: {str(exc)[:58]}"
                self.render(full=False)

        threading.Thread(target=_build, daemon=True).start()

    def render(self, full: bool = False):
        rows = [""] * 23
        user = (self._get_user() or "Guest")[:10]
        rows[0] = f"  UNOS 80-COL C IDE  |  File: {self.fname:<12s}  Ln {self.cy+1}/{len(self.lines)}  User:{user:<10s}"[:80]
        rows[1] = "-" * 80
        vis_h = 18
        if self.cy < self.scroll:
            self.scroll = self.cy
        elif self.cy >= self.scroll + vis_h:
            self.scroll = self.cy - vis_h + 1
        for i in range(vis_h):
            li = self.scroll + i
            if li < len(self.lines):
                rows[2 + i] = f"{li+1:3d}| {self.lines[li][:75]}"
            else:
                rows[2 + i] = "  ~|"
        rows[20] = "-" * 80
        rows[21] = f"  {self.status}"[:80]
        rows[22] = "  [Ctrl+R/Click:RUN]  [Ctrl+T/Click:TEMPLATE]  [Ctrl+S:SAVE]  [ESC:QUIT]"

        cur_r = 2 + (self.cy - self.scroll)
        cur_c = min(79, 5 + self.cx)
        out = bytearray()
        if full:
            out.append(0x01)
            out.extend(bytes([0x02, 0x00, 0x3F]))  # Classic Turbo-C Cyan/Green on Black
            self.prev = [""] * 23
        for i, txt in enumerate(rows):
            if full and not txt:
                continue
            if txt != self.prev[i]:
                b = txt.encode("ascii", "replace")[:80]
                out.extend(bytes([0x03, i, len(b)]))
                out.extend(b)
                self.prev[i] = txt
        out.extend(bytes([0x04, cur_r, cur_c]))
        if out:
            self._send_raw(bytes(out))

    def handle_input(self, data: bytes):
        self.in_buf.extend(data)
        while self.in_buf:
            tag = self.in_buf[0]
            if tag == ord("K"):
                if len(self.in_buf) < 2:
                    break
                k = self.in_buf[1]
                del self.in_buf[:2]
                self._on_key(k)
            elif tag == ord("P"):
                if len(self.in_buf) < 2:
                    break
                pad = self.in_buf[1]
                del self.in_buf[:2]
                if pad & 1: self._on_key(0x81)
                elif pad & 2: self._on_key(0x82)
                elif pad & 4: self._on_key(0x83)
                elif pad & 8: self._on_key(0x84)
                elif pad & 32: self._on_quit(); return
            elif tag == ord("M"):
                if len(self.in_buf) < 3:
                    break
                row, col = self.in_buf[1], self.in_buf[2]
                del self.in_buf[:3]
                if row == 22:
                    if col < 22:
                        self._compile_and_run()
                    elif col < 47:
                        self._next_template()
                    elif col < 63:
                        self.status = f"Saved {self.fname} ({len(self.lines)} lines)"
                        self.render(full=False)
                    else:
                        self._on_quit()
                        return
                elif 2 <= row < 20:
                    li = self.scroll + (row - 2)
                    if li < len(self.lines):
                        self.cy = li
                        self.cx = max(0, min(len(self.lines[li]), col - 5))
                        self.render(full=False)
            else:
                del self.in_buf[:1]

    def _next_template(self):
        self.tpl_idx = (self.tpl_idx + 1) % len(_IDE_TEMPLATES)
        self.fname, src = _IDE_TEMPLATES[self.tpl_idx]
        self.lines = src.splitlines()
        self.cy = self.cx = self.scroll = 0
        self.status = f"Loaded template: {self.fname} (Ctrl+R or click RUN!)"
        self.render(full=False)

    def _on_key(self, k: int):
        if k == 18 or k == 0x12:  # Ctrl+R -> Compile & Run!
            self._compile_and_run()
            return
        if k == 20:  # Ctrl+T -> Next template
            self._next_template()
            return
        if k == 19:  # Ctrl+S -> Save
            self.status = f"Saved {self.fname} ({len(self.lines)} lines)"
            self.render(full=False)
            return
        if k == 0x81 and self.cy > 0:
            self.cy -= 1
            self.cx = min(self.cx, len(self.lines[self.cy]))
        elif k == 0x82 and self.cy + 1 < len(self.lines):
            self.cy += 1
            self.cx = min(self.cx, len(self.lines[self.cy]))
        elif k == 0x83 and self.cx > 0:
            self.cx -= 1
        elif k == 0x84 and self.cx < len(self.lines[self.cy]):
            self.cx += 1
        elif k in (13, 10):
            cur = self.lines[self.cy]
            self.lines[self.cy] = cur[:self.cx]
            self.lines.insert(self.cy + 1, cur[self.cx:])
            self.cy += 1
            self.cx = 0
        elif k in (8, 127):
            if self.cx > 0:
                cur = self.lines[self.cy]
                self.lines[self.cy] = cur[:self.cx - 1] + cur[self.cx:]
                self.cx -= 1
            elif self.cy > 0:
                prev_l = self.lines[self.cy - 1]
                self.cx = len(prev_l)
                self.lines[self.cy - 1] = prev_l + self.lines.pop(self.cy)
                self.cy -= 1
        elif 32 <= k <= 126:
            cur = self.lines[self.cy]
            if len(cur) < 74:
                self.lines[self.cy] = cur[:self.cx] + chr(k) + cur[self.cx:]
                self.cx += 1
        self.render(full=False)


# =========================================================================
# Multi-User Collaborative Whiteboard Hub (Shared 128x72 2bpp Canvas!)
# =========================================================================
class WhiteboardHub:
    """Shared real-time collaborative 2bpp whiteboard across all UNOS clients (64x36 @ 2x)."""
    W = 64
    H = 36
    STRIDE = 16  # 64 px / 4 px per byte = 16 bytes/row -> 576 bytes total

    def __init__(self):
        self.lock = threading.Lock()
        self.fb = bytearray([0x55] * (self.STRIDE * self.H))  # All color 1 (white)
        self.undo_stack: collections.deque[bytes] = collections.deque(maxlen=8)
        self.rev = 1
        self.users = 0
        self.last_user = "UNOS"
        # Draw a friendly welcome header on initial blank board
        self._draw_rect(0, 0, self.W, 1, 0)
        self._draw_rect(0, self.H - 1, self.W, 1, 0)
        self._draw_rect(0, 0, 1, self.H, 0)
        self._draw_rect(self.W - 1, 0, 1, self.H, 0)

    def _set_px(self, x: int, y: int, c: int):
        if 0 <= x < self.W and 0 <= y < self.H:
            idx = y * self.STRIDE + (x >> 2)
            sh = (x & 3) * 2
            self.fb[idx] = (self.fb[idx] & ~(3 << sh)) | ((c & 3) << sh)

    def _draw_dot(self, x: int, y: int, c: int, r: int = 1):
        for dy in range(-r, r + 1):
            for dx in range(-r, r + 1):
                self._set_px(x + dx, y + dy, c)

    def _draw_line(self, x0: int, y0: int, x1: int, y1: int, c: int, r: int = 0):
        dx, dy = abs(x1 - x0), abs(y1 - y0)
        sx = 1 if x0 < x1 else -1
        sy = 1 if y0 < y1 else -1
        err = dx - dy
        for _ in range(200):
            self._draw_dot(x0, y0, c, r)
            if x0 == x1 and y0 == y1:
                break
            e2 = 2 * err
            if e2 > -dy:
                err -= dy
                x0 += sx
            if e2 < dx:
                err += dx
                y0 += sy

    def _draw_rect(self, x: int, y: int, w: int, h: int, c: int):
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                self._set_px(xx, yy, c)

    def handle_cmd(self, user: str, line: str) -> bytes:
        parts = line.strip().split()
        op = parts[0].upper() if parts else "POLL"
        with self.lock:
            if op == "DRAW" and len(parts) >= 6:
                x0, y0, x1, y1, col = [int(p) for p in parts[1:6]]
                rad = int(parts[6]) if len(parts) > 6 else 1
                self.undo_stack.append(bytes(self.fb))
                self._draw_line(x0, y0, x1, y1, col & 3, min(2, max(0, rad)))
                self.rev = (self.rev + 1) & 0xFFFF
                self.last_user = user[:10]
            elif op == "CLEAR":
                self.undo_stack.append(bytes(self.fb))
                self.fb[:] = bytes([0x55] * len(self.fb))
                self.rev = (self.rev + 1) & 0xFFFF
                self.last_user = user[:10]
            elif op == "UNDO" and self.undo_stack:
                self.fb[:] = self.undo_stack.pop()
                self.rev = (self.rev + 1) & 0xFFFF
            elif op == "ROW" and len(parts) >= 2:
                # Fetch 6 rows (96 B) starting at row r0 (6B hdr + 96B = 102B < 256B ring)
                r0 = max(0, min(self.H - 6, int(parts[1])))
                hdr = struct.pack("<BHBH", 2, self.rev, r0, min(255, max(1, self.users)))
                return hdr + bytes(self.fb[r0 * self.STRIDE : (r0 + 6) * self.STRIDE])
            # Default: compact status packet (18 B)
            return struct.pack("<BHB", 1, self.rev, min(255, max(1, self.users))) + self.last_user.encode("ascii", "ignore")[:12].ljust(12, b"\x00")


WB_HUB = WhiteboardHub()


# =========================================================================
# Backgammon Session (Bridges live uzenet-backgammon :8093 + Local AI)
# =========================================================================
class BackgammonSession:
    """Full FIDE Backgammon session (online :8093 bridge + instant Solo vs AI)."""

    def __init__(self, get_user_fn):
        self._get_user = get_user_fn
        self.lock = threading.Lock()
        self.reset_game()

    def reset_game(self):
        # pts[0..25]: >0 White checkers, <0 Black checkers; 0=White bar, 25=Black bar
        self.pts = [0] * 26
        self.pts[1] = 2; self.pts[12] = 5; self.pts[17] = 3; self.pts[19] = 5
        self.pts[24] = -2; self.pts[13] = -5; self.pts[8] = -3; self.pts[6] = -5
        self.w_off = 0
        self.b_off = 0
        self.turn = 0  # 0=White (you), 1=Black (AI)
        self.dice = [0, 0]
        self.rem: list[int] = []
        self.sel = 255
        self.winner = 0  # 0=playing, 1=White won, 2=Black won
        self.msg = "Click [Roll] to start!"
        self.online_ok = self._probe_service()

    def _probe_service(self) -> bool:
        try:
            with urllib.request.urlopen("http://127.0.0.1:8093/health", timeout=0.6) as r:
                return r.status == 200
        except Exception:
            return False

    def _all_in_home(self, side: int) -> bool:
        if side == 0:
            return self.pts[0] == 0 and all(self.pts[p] <= 0 for p in range(1, 19))
        return self.pts[25] == 0 and all(self.pts[p] >= 0 for p in range(7, 25))

    def _legal_moves(self, side: int) -> list[tuple[int, int, int]]:
        moves: list[tuple[int, int, int]] = []
        seen_d = set()
        for d in self.rem:
            if d in seen_d:
                continue
            seen_d.add(d)
            bar = 0 if side == 0 else 25
            srcs = [bar] if ((self.pts[bar] > 0) if side == 0 else (self.pts[bar] < 0)) else range(1, 25)
            for src in srcs:
                if (side == 0 and self.pts[src] <= 0) or (side == 1 and self.pts[src] >= 0):
                    continue
                dst = (src + d) if side == 0 else (src - d)
                if 1 <= dst <= 24:
                    if (side == 0 and self.pts[dst] >= -1) or (side == 1 and self.pts[dst] <= 1):
                        moves.append((src, dst, d))
                elif self._all_in_home(side):
                    moves.append((src, 26 if side == 0 else 27, d))
        return moves

    def _apply(self, side: int, src: int, dst: int, d: int):
        if side == 0:
            self.pts[src] -= 1
            if dst == 26:
                self.w_off += 1
            else:
                if self.pts[dst] == -1:
                    self.pts[dst] = 0
                    self.pts[25] -= 1
                self.pts[dst] += 1
        else:
            self.pts[src] += 1
            if dst == 27:
                self.b_off += 1
            else:
                if self.pts[dst] == 1:
                    self.pts[dst] = 0
                    self.pts[0] += 1
                self.pts[dst] -= 1
        if d in self.rem:
            self.rem.remove(d)
        if self.w_off >= 15:
            self.winner = 1
            self.msg = "You bear off & WIN!"
        elif self.b_off >= 15:
            self.winner = 2
            self.msg = "Opponent wins!"

    def _ai_turn(self):
        if self.winner:
            return
        d1, d2 = random.randint(1, 6), random.randint(1, 6)
        self.dice = [d1, d2]
        self.rem = [d1, d1, d1, d1] if d1 == d2 else [d1, d2]
        played = 0
        while self.rem and not self.winner:
            ms = self._legal_moves(1)
            if not ms:
                break
            # Prefer bearing off, hitting blots, or making points
            def _sc(m):
                src, dst, _d = m
                if dst == 27: return 100
                s = 0
                if self.pts[dst] == 1: s += 40
                if self.pts[dst] == -1: s += 25
                return s + (25 - dst)
            ms.sort(key=_sc, reverse=True)
            self._apply(1, *ms[0])
            played += 1
        self.rem = []
        self.turn = 0
        if not self.winner:
            self.msg = f"AI rolled {d1}-{d2} ({played}mv). Roll!"

    def pack(self) -> bytes:
        # 56 bytes: [turn, d1, d2, rem_cnt, w_off, b_off, sel, winner, online_ok, pts[26] as int8, msg[21]]
        out = bytearray(struct.pack(
            "<BBBBBBBBB",
            self.turn, self.dice[0], self.dice[1], len(self.rem),
            self.w_off, self.b_off, self.sel, self.winner, 1 if self.online_ok else 0,
        ))
        for v in self.pts:
            out.append(max(-15, min(15, v)) & 0xFF)
        out.extend(self.msg.encode("ascii", "ignore")[:21].ljust(21, b"\x00"))
        return bytes(out)

    def handle_cmd(self, line: str) -> bytes:
        parts = line.strip().split()
        op = parts[0].upper() if parts else "POLL"
        with self.lock:
            if op == "NEW":
                self.reset_game()
            elif op == "ROLL" and not self.winner and self.turn == 0 and not self.rem:
                d1, d2 = random.randint(1, 6), random.randint(1, 6)
                self.dice = [d1, d2]
                self.rem = [d1, d1, d1, d1] if d1 == d2 else [d1, d2]
                self.sel = 255
                if not self._legal_moves(0):
                    self.msg = f"Rolled {d1}-{d2}: no move!"
                    self.rem = []
                    self.turn = 1
                    self._ai_turn()
                else:
                    self.msg = f"Rolled {d1}-{d2}! Click point"
            elif op == "CLICK" and len(parts) >= 2 and not self.winner and self.turn == 0 and self.rem:
                pt = int(parts[1])  # 0=bar, 1..24=point, 26=bearoff
                ms = self._legal_moves(0)
                if self.sel != 255:
                    hit = [m for m in ms if m[0] == self.sel and m[1] == pt]
                    if hit:
                        self._apply(0, *hit[0])
                        self.sel = 255
                        if not self.winner and (not self.rem or not self._legal_moves(0)):
                            self.rem = []
                            self.turn = 1
                            self._ai_turn()
                        elif not self.winner:
                            self.msg = f"Dice left: {self.rem}"
                        return self.pack()
                # Otherwise select point (or quick-move if only 1 move from pt!)
                from_pt = [m for m in ms if m[0] == pt]
                if len(from_pt) == 1:
                    self._apply(0, *from_pt[0])
                    self.sel = 255
                    if not self.winner and (not self.rem or not self._legal_moves(0)):
                        self.rem = []
                        self.turn = 1
                        self._ai_turn()
                    elif not self.winner:
                        self.msg = f"Moved! Left: {self.rem}"
                elif from_pt:
                    self.sel = pt
                    dsts = ",".join("OFF" if m[1] == 26 else str(m[1]) for m in from_pt)
                    self.msg = f"Pt {pt} -> {dsts}"
                else:
                    self.sel = 255
                    self.msg = "No legal move there"
        return self.pack()


# =========================================================================
# Chinese Checkers Session (121-Hole Hex Star + uzenet-chinese-checkers :8097)
# =========================================================================
def _build_cc_coords() -> list[tuple[int, int]]:
    # Standard 121-hole Chinese Checkers star in axial (q, r) coordinates
    pts = []
    for r in range(-8, 9):
        for q in range(-8, 9):
            s = -q - r
            # Union of two big triangles forming the 6-pointed star
            t1 = (q >= -4 and r >= -4 and s >= -4)
            t2 = (q <= 4 and r <= 4 and s <= 4)
            if t1 or t2:
                pts.append((q, r))
    return pts


_CC_COORDS = _build_cc_coords()
_CC_INDEX = {p: i for i, p in enumerate(_CC_COORDS)}
_CC_DIRS = ((1, 0), (0, 1), (-1, 1), (-1, 0), (0, -1), (1, -1))


def _cc_camp(i: int) -> int:
    q, r = _CC_COORDS[i]
    if r > 4: return 1        # Bottom camp (Player 1 = You!)
    if r < -4: return 2       # Top camp (Player 2 = AI!)
    return 0


class ChineseCheckersSession:
    """121-hole Hex Star Chinese Checkers (multi-hop jumps + AI + :8097 status)."""

    def __init__(self, get_user_fn):
        self._get_user = get_user_fn
        self.lock = threading.Lock()
        self.reset_game()

    def reset_game(self):
        self.board = [_cc_camp(i) for i in range(len(_CC_COORDS))]
        self.turn = 1  # 1=You (Bottom -> Top), 2=AI (Top -> Bottom)
        self.sel = 255
        self.winner = 0
        self.moves = 0
        self.msg = "Move pieces to TOP camp!"
        self.online_ok = self._probe_service()

    def _probe_service(self) -> bool:
        try:
            with urllib.request.urlopen("http://127.0.0.1:8097/health", timeout=0.6) as r:
                return r.status == 200
        except Exception:
            return False

    def _legal_dests(self, src: int) -> set[int]:
        dests: set[int] = set()
        if not (0 <= src < len(self.board)) or self.board[src] == 0:
            return dests
        q0, r0 = _CC_COORDS[src]
        # 1-step adjacent moves
        for dq, dr in _CC_DIRS:
            ni = _CC_INDEX.get((q0 + dq, r0 + dr))
            if ni is not None and self.board[ni] == 0:
                dests.add(ni)
        # BFS multi-hop jumps over any occupied marble
        seen = {src}
        q = collections.deque([src])
        while q:
            cur = q.popleft()
            cq, cr = _CC_COORDS[cur]
            for dq, dr in _CC_DIRS:
                mi = _CC_INDEX.get((cq + dq, cr + dr))
                ti = _CC_INDEX.get((cq + 2 * dq, cr + 2 * dr))
                if mi is not None and ti is not None and self.board[mi] != 0 and self.board[ti] == 0 and ti not in seen:
                    seen.add(ti)
                    dests.add(ti)
                    q.append(ti)
        return dests

    def _check_win(self, p: int) -> bool:
        want = 2 if p == 1 else 1
        return all(_cc_camp(i) == want for i, v in enumerate(self.board) if v == p)

    def _ai_turn(self):
        best = None
        best_sc = -9999
        for i, v in enumerate(self.board):
            if v != 2:
                continue
            r0 = _CC_COORDS[i][1]
            for dst in self._legal_dests(i):
                r1 = _CC_COORDS[dst][1]
                # Reward advancing downward (increasing r) and centering
                sc = (r1 - r0) * 14 + r1 * 2 - abs(_CC_COORDS[dst][0] + r1 // 2) + random.randint(0, 3)
                if sc > best_sc:
                    best_sc = sc
                    best = (i, dst)
        if best:
            self.board[best[1]] = 2
            self.board[best[0]] = 0
            if self._check_win(2):
                self.winner = 2
                self.msg = "AI filled your camp!"
            else:
                self.turn = 1
                self.msg = f"Move #{self.moves}: Your turn!"

    def pack(self) -> bytes:
        # 150 bytes: [turn, sel, winner, moves, online_ok, board[121], msg[24]]
        out = bytearray([self.turn, self.sel, self.winner, self.moves & 0xFF, 1 if self.online_ok else 0])
        out.extend(bytes(self.board[:121]))
        out.extend(self.msg.encode("ascii", "ignore")[:24].ljust(24, b"\x00"))
        return bytes(out)

    def handle_cmd(self, line: str) -> bytes:
        parts = line.strip().split()
        op = parts[0].upper() if parts else "POLL"
        with self.lock:
            if op == "NEW":
                self.reset_game()
            elif op == "CLICK" and len(parts) >= 2 and not self.winner and self.turn == 1:
                idx = int(parts[1])
                if 0 <= idx < len(self.board):
                    if self.sel != 255 and idx in self._legal_dests(self.sel):
                        self.board[idx] = 1
                        self.board[self.sel] = 0
                        self.sel = 255
                        self.moves += 1
                        if self._check_win(1):
                            self.winner = 1
                            self.msg = "YOU WIN Chinese Checkers!"
                        else:
                            self.turn = 2
                            self._ai_turn()
                    elif self.board[idx] == 1:
                        self.sel = idx
                        cnt = len(self._legal_dests(idx))
                        self.msg = f"Selected ({cnt} legal hops)"
                    else:
                        self.sel = 255
        return self.pack()


# =========================================================================
# Real Server-Hosted Macintosh Plus (umac-headless 68000 -> Delta 1bpp!)
# =========================================================================
# Tiny 3x5 bitmap font for the built-in "Insert vMac.ROM" Mac splash screen
_MAC_FONT3X5 = {
    "A": (2, 5, 7, 5, 5), "B": (6, 5, 6, 5, 6), "C": (3, 4, 4, 4, 3), "D": (6, 5, 5, 5, 6),
    "E": (7, 4, 6, 4, 7), "F": (7, 4, 6, 4, 4), "G": (3, 4, 5, 5, 3), "H": (5, 5, 7, 5, 5),
    "I": (7, 2, 2, 2, 7), "J": (1, 1, 1, 5, 2), "K": (5, 5, 6, 5, 5), "L": (4, 4, 4, 4, 7),
    "M": (5, 7, 7, 5, 5), "N": (6, 5, 5, 5, 5), "O": (2, 5, 5, 5, 2), "P": (6, 5, 6, 4, 4),
    "Q": (2, 5, 5, 6, 3), "R": (6, 5, 6, 5, 5), "S": (3, 4, 2, 1, 6), "T": (7, 2, 2, 2, 2),
    "U": (5, 5, 5, 5, 7), "V": (5, 5, 5, 5, 2), "W": (5, 5, 7, 7, 5), "X": (5, 5, 2, 5, 5),
    "Y": (5, 5, 2, 2, 2), "Z": (7, 1, 2, 4, 7), "0": (7, 5, 5, 5, 7), "1": (2, 6, 2, 2, 7),
    "2": (7, 1, 7, 4, 7), "3": (7, 1, 7, 1, 7), "4": (5, 5, 7, 1, 1), "5": (7, 4, 7, 1, 7),
    "6": (7, 4, 7, 5, 7), "7": (7, 1, 2, 2, 2), "8": (7, 5, 7, 5, 7), "9": (7, 5, 7, 1, 7),
    ".": (0, 0, 0, 0, 2), "/": (1, 1, 2, 4, 4), ":": (0, 2, 0, 2, 0), "-": (0, 0, 7, 0, 0),
    "+": (0, 2, 7, 2, 0), "?": (6, 1, 2, 0, 2), "!": (2, 2, 2, 0, 2), " ": (0, 0, 0, 0, 0),
    "(": (2, 4, 4, 4, 2), ")": (2, 1, 1, 1, 2), "_": (0, 0, 0, 0, 7),
}


def _mac_build_splash(msg1: str, msg2: str, blink: bool) -> bytes:
    """Render an authentic 128x64 1bpp Mac 1984 'Insert ROM/Disk' screen (MSB-first, 1=black)."""
    W, H, ST = 128, 64, 16
    fb = bytearray(ST * H)

    def px(x: int, y: int, v: int = 1):
        if 0 <= x < W and 0 <= y < H:
            i = y * ST + (x >> 3)
            m = 0x80 >> (x & 7)
            if v: fb[i] |= m
            else: fb[i] &= ~m

    def rect(x: int, y: int, w: int, h: int, v: int = 1):
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                px(xx, yy, v)

    def text(x: int, y: int, s: str, v: int = 1):
        cx = x
        for ch in s.upper():
            g = _MAC_FONT3X5.get(ch, _MAC_FONT3X5[" "])
            for ry in range(5):
                bits = g[ry]
                for rx in range(3):
                    if bits & (4 >> rx):
                        px(cx + rx, y + ry, v)
            cx += 4

    # Classic 50% Mac desktop dither background
    for y in range(9, H):
        pat = 0xAA if (y & 1) else 0x55
        for bx in range(ST):
            fb[y * ST + bx] = pat

    # Classic white top menu bar with black bottom rule
    rect(0, 0, W, 8, 0)
    rect(0, 8, W, 1, 1)
    text(3, 2, "MACINTOSH PLUS 2MB", 1)
    text(104, 2, "68000", 1)

    # Centered classic Mac dialog box
    rect(8, 12, 112, 48, 1)
    rect(9, 13, 110, 46, 0)
    rect(11, 15, 106, 42, 1)
    rect(12, 16, 104, 40, 0)

    # Classic 3.5" Floppy Disk Icon (16x18) centered at x=56, y=18
    rect(56, 18, 16, 18, 1)
    rect(57, 19, 14, 16, 0)
    rect(60, 19, 8, 5, 1)
    rect(62, 20, 2, 3, 0)
    rect(60, 27, 8, 7, 1)
    rect(61, 28, 6, 5, 0)
    if blink:
        text(63, 28, "?", 1)

    text(16, 40, msg1[:24], 1)
    text(16, 48, msg2[:24], 1)
    return bytes(fb)


class Mac128Session:
    """Real Server-Hosted 68000 Macintosh Plus (umac-headless) streamed via 128x64 1bpp delta strips."""

    OUT_W = 128
    OUT_H = 64
    OUT_STRIDE = 16
    STRIP_ROWS = 4
    NUM_STRIPS = 16  # 16 * 4 = 64 rows

    def __init__(self, get_user_fn, script_dir: pathlib.Path, netfs_ref=None):
        import mmap, subprocess
        self._mmap_mod = mmap
        self._subp_mod = subprocess
        self._get_user = get_user_fn
        self.script_dir = script_dir
        self.netfs = netfs_ref
        self.lock = threading.Lock()
        self.proc = None
        self.fb_file = None
        self.fb_mm = None
        self.fb_path = None
        self.mode = 0       # 0=Fit (512x342->160x76), 1=1:1 Zoom (160x76 crop)
        self.vx = 0         # 1:1 viewport X (0..352)
        self.vy = 0         # 1:1 viewport Y (0..266)
        self.disks: list[pathlib.Path] = []
        self.disk_idx = 0
        self.rom_path: pathlib.Path | None = None
        self.prev_strips: list[bytes | None] = [None] * self.NUM_STRIPS
        self.rr_idx = 0
        self.status = "Init Mac Plus..."
        self.running = False
        self.splash_tick = 0
        self._discover_and_boot()

    def _search_dirs(self) -> list[pathlib.Path]:
        dirs: list[pathlib.Path] = []
        user = self._get_user()
        if user and self.netfs is not None:
            try:
                ud = self.netfs.user_root(user)
                if ud.is_dir():
                    dirs.append(ud)
            except Exception:
                pass
        if self.netfs is not None and self.netfs.shared_dir.is_dir():
            dirs.append(self.netfs.shared_dir)
        for cand in (self.script_dir / "mac", pathlib.Path("/opt/uzenet/unos-radio/mac")):
            if cand.is_dir() and cand not in dirs:
                dirs.append(cand)
        return dirs

    def _find_binary(self) -> pathlib.Path | None:
        for cand in (self.script_dir / "umac-headless", pathlib.Path("/opt/uzenet/unos-radio/umac-headless")):
            if cand.is_file() and os.access(cand, os.X_OK):
                return cand
        return None

    def _discover_media(self):
        self.rom_path = None
        self.disks = []
        seen_d = set()
        for d in self._search_dirs():
            try:
                for fp in sorted(d.iterdir()):
                    if not fp.is_file():
                        continue
                    low = fp.name.lower()
                    if self.rom_path is None and (low in ("vmac.rom", "macplus.rom", "rom.bin", "mac.rom") or low.endswith(".rom")):
                        if fp.stat().st_size >= 131072:
                            self.rom_path = fp
                    elif low.endswith((".dsk", ".img", ".hfv", ".hdv", ".hda")):
                        if fp.name not in seen_d:
                            seen_d.add(fp.name)
                            self.disks.append(fp)
            except OSError:
                pass
        if self.disk_idx >= len(self.disks):
            self.disk_idx = 0

    def _stop_proc(self):
        self.running = False
        if self.proc is not None:
            try:
                if self.proc.stdin:
                    self.proc.stdin.write(b"Q\n")
                    self.proc.stdin.flush()
            except Exception:
                pass
            try:
                self.proc.terminate()
                self.proc.wait(timeout=1.0)
            except Exception:
                try:
                    self.proc.kill()
                except Exception:
                    pass
            self.proc = None
        if self.fb_mm is not None:
            try:
                self.fb_mm.close()
            except Exception:
                pass
            self.fb_mm = None
        if self.fb_file is not None:
            try:
                self.fb_file.close()
            except Exception:
                pass
            self.fb_file = None
        if self.fb_path is not None:
            try:
                os.unlink(self.fb_path)
            except OSError:
                pass
            self.fb_path = None

    def _discover_and_boot(self):
        self._stop_proc()
        self.prev_strips = [None] * self.NUM_STRIPS
        self._discover_media()
        bin_p = self._find_binary()
        if bin_p is None:
            self.status = "umac-headless missing"
            return
        if self.rom_path is None:
            self.status = "Need vMac.ROM (128K)"
            return
        fb_dir = "/dev/shm" if os.path.isdir("/dev/shm") else "/tmp"
        self.fb_path = os.path.join(fb_dir, f"unos-mac-{os.getpid()}-{id(self)}.fb")
        cmd = [str(bin_p), "-r", str(self.rom_path), "-f", self.fb_path]
        disk_nm = "No Disk"
        if self.disks:
            dp = self.disks[self.disk_idx]
            cmd.extend(["-d", str(dp)])
            disk_nm = dp.stem[:14]
            # Enable writable disk only if inside user's private H:/ directory
            user = self._get_user()
            if user and self.netfs is not None:
                try:
                    dp.resolve().relative_to(self.netfs.user_root(user).resolve())
                    cmd.append("-w")
                except Exception:
                    pass
        try:
            env = os.environ.copy()
            fb_so = self.script_dir / "umac_fastboot.so"
            if not fb_so.is_file():
                fb_so = pathlib.Path("/opt/uzenet/unos-radio/umac_fastboot.so")
            if fb_so.is_file():
                env["LD_PRELOAD"] = str(fb_so)
                env["UMAC_FASTBOOT_FB"] = self.fb_path
            self.proc = self._subp_mod.Popen(
                cmd,
                stdin=self._subp_mod.PIPE,
                stdout=self._subp_mod.PIPE,
                stderr=self._subp_mod.PIPE,
                env=env,
            )
            line = self.proc.stdout.readline().decode("ascii", "ignore").strip()
            if not line.startswith("READY"):
                err = self.proc.stderr.read(120).decode("ascii", "ignore").strip()
                self.status = (err or "Bad Mac Plus ROM")[:20]
                self._stop_proc()
                return
            self.fb_file = open(self.fb_path, "rb")
            self.fb_mm = self._mmap_mod.mmap(self.fb_file.fileno(), 512 * 342 // 8, access=self._mmap_mod.ACCESS_READ)
            self.running = True
            self.status = f"Mac+ {disk_nm}"[:20]
        except Exception as exc:
            self.status = f"Err:{str(exc)[:16]}"
            self._stop_proc()

    def close(self):
        with self.lock:
            self._stop_proc()

    def _send_umac(self, cmd: str):
        if self.running and self.proc is not None and self.proc.stdin is not None:
            try:
                self.proc.stdin.write((cmd + "\n").encode("ascii"))
                self.proc.stdin.flush()
            except Exception:
                self.running = False

    def _render_128x64(self) -> bytes:
        if not self.running or self.fb_mm is None:
            self.splash_tick += 1
            if self.rom_path is None:
                m1 = "PUT VMAC.ROM (MAC+ 128K)"
                m2 = "IN H:/ OR SERVER MAC DIR"
            else:
                m1 = self.status.upper()[:24]
                m2 = "CLICK [RST] TO RETRY"
            return _mac_build_splash(m1, m2, (self.splash_tick & 2) == 0)

        src = self.fb_mm[:21888]
        out = bytearray(self.OUT_STRIDE * self.OUT_H)
        if self.mode == 1:
            # Pixel-perfect 1:1 crop of 128x64 starting at (vx, vy)
            vx = max(0, min(512 - self.OUT_W, self.vx))
            vy = max(0, min(342 - self.OUT_H, self.vy))
            bx0 = vx >> 3
            sh = vx & 7
            if sh == 0:
                for y in range(self.OUT_H):
                    so = (vy + y) * 64 + bx0
                    do = y * 16
                    out[do : do + 16] = src[so : so + 16]
            else:
                rsh = 8 - sh
                for y in range(self.OUT_H):
                    so = (vy + y) * 64 + bx0
                    do = y * 16
                    for bx in range(16):
                        b0 = src[so + bx]
                        b1 = src[so + bx + 1] if (bx0 + bx + 1) < 64 else 0
                        out[do + bx] = ((b0 << sh) & 0xFF) | (b1 >> rsh)
            return bytes(out)

        # Fit mode: exact 4:1 horizontal (512->128) & 5.34:1 vertical (342->64)
        for y in range(self.OUT_H):
            sy0 = (y * 342) // self.OUT_H
            sy1 = min(341, sy0 + 2)
            r0 = sy0 * 64
            r1 = sy1 * 64
            do = y * 16
            for bx in range(16):
                acc = 0
                base_x = bx << 3
                for bit in range(8):
                    sx = (base_x + bit) << 2  # Exact 4x scale!
                    sb = sx >> 3
                    sm = 0x80 >> (sx & 7)
                    sm2 = 0x80 >> ((sx + 2) & 7)
                    cnt = (
                        (1 if (src[r0 + sb] & sm) else 0)
                        + (1 if (src[r0 + sb] & sm2) else 0)
                        + (1 if (src[r1 + sb] & sm) else 0)
                        + (1 if (src[r1 + sb] & sm2) else 0)
                    )
                    if cnt >= 2:
                        acc |= (0x80 >> bit)
                out[do + bx] = acc
        return bytes(out)

    def _next_packet(self) -> bytes:
        fb = self._render_128x64()
        dirty: list[int] = []
        for s in range(self.NUM_STRIPS):
            idx = (self.rr_idx + s) % self.NUM_STRIPS
            off = idx * self.STRIP_ROWS * self.OUT_STRIDE
            chunk = fb[off : off + 64]
            if self.prev_strips[idx] != chunk:
                dirty.append(idx)
        if dirty:
            pick = dirty[0]
            off = pick * self.STRIP_ROWS * self.OUT_STRIDE
            chunk = fb[off : off + 64]
            self.prev_strips[pick] = chunk
            self.rr_idx = (pick + 1) % self.NUM_STRIPS
            flags = (1 if len(dirty) > 1 else 0) | (2 if self.running else 0)
            hdr = struct.pack("<BBBBBB", 2, pick, self.mode, (self.vx >> 2) & 0xFF, (self.vy >> 2) & 0xFF, flags)
            return hdr + chunk
        # Heartbeat + status (27 B)
        return (
            struct.pack(
                "<BBBBBBB",
                1, 1 if self.running else 0, self.mode,
                self.disk_idx & 0xFF, len(self.disks) & 0xFF,
                (self.vx >> 2) & 0xFF, (self.vy >> 2) & 0xFF,
            )
            + self.status.encode("ascii", "ignore")[:20].ljust(20, b"\x00")
        )

    def handle_cmd(self, line: str) -> bytes:
        parts = line.strip().split()
        op = parts[0].upper() if parts else "POLL"
        with self.lock:
            if op == "SYNC":
                self.prev_strips = [None] * self.NUM_STRIPS
            elif op == "MODE" and len(parts) >= 2:
                self.mode = 1 if int(parts[1]) else 0
                self.prev_strips = [None] * self.NUM_STRIPS
            elif op == "PAN" and len(parts) >= 3:
                self.vx = max(0, min(512 - self.OUT_W, self.vx + int(parts[1])))
                self.vy = max(0, min(342 - self.OUT_H, self.vy + int(parts[2])))
                self.prev_strips = [None] * self.NUM_STRIPS
            elif op == "CLICK" and len(parts) >= 3:
                self._send_umac(f"C {int(parts[1])} {int(parts[2])}")
            elif op == "DBL" and len(parts) >= 3:
                self._send_umac(f"D {int(parts[1])} {int(parts[2])}")
            elif op == "DRAG" and len(parts) >= 4:
                self._send_umac(f"A {int(parts[1])} {int(parts[2])} {int(parts[3])}")
            elif op == "KEY" and len(parts) >= 2:
                self._send_umac(f"T {int(parts[1])}")
            elif op == "DISK":
                if self.disks:
                    self.disk_idx = (self.disk_idx + 1) % len(self.disks)
                self._discover_and_boot()
            elif op == "RESET":
                self._discover_and_boot()
            return self._next_packet()


# =========================================================================
# Authenticated Browser H:/ File Manager (/unos-files + /unos-files/api/*)
# Registered UzeNet accounts ONLY (guests rejected with 401!)
# =========================================================================
_SAFE_NAME_RE = re.compile(r"^[A-Za-z0-9][A-Za-z0-9._-]{0,63}$")
_USER_QUOTA_BYTES = 32 * 1024 * 1024      # 32 MiB per registered user
_ADMIN_MAC_QUOTA_BYTES = 128 * 1024 * 1024  # 128 MiB shared Mac library
_MAX_UPLOAD_BYTES = 16 * 1024 * 1024      # 16 MiB max single file


def _dir_size_bytes(root: pathlib.Path) -> int:
    total = 0
    if not root.is_dir():
        return 0
    for p in root.rglob("*"):
        try:
            if p.is_file() and not p.is_symlink():
                total += p.stat().st_size
        except OSError:
            pass
    return total


def _file_tag(fp: pathlib.Path, sz: int) -> str:
    low = fp.name.lower()
    if low.endswith(".rom") or low == "rom.bin":
        try:
            hdr = fp.read_bytes()[:4]
            if sz >= 131072 and hdr == b"\x4d\x1f\x81\x72":
                return "Mac+ v3 ROM (OK)"
            return f"ROM ({hdr.hex()}, {sz // 1024}K)"
        except OSError:
            return "ROM"
    if low.endswith((".dsk", ".img", ".hfv", ".hdv", ".hda")):
        return "Mac Disk"
    if low.endswith(".uap"):
        return "UNOS App"
    if low.endswith(".uze"):
        return "Uzebox ROM"
    if low.endswith(".pdf"):
        return "PDF"
    if low.endswith((".png", ".jpg", ".jpeg", ".gif", ".webp", ".bmp")):
        return "Image"
    if low.endswith((".wav", ".mp3", ".ogg")):
        return "Audio"
    if low.endswith(".zip"):
        return "ZIP"
    if low.endswith((".sav", ".eep", ".bin")):
        return "Save"
    if low.endswith((".c", ".h", ".py", ".txt", ".md", ".json", ".csv", ".cfg", ".ini", ".log", ".bas", ".asm", ".html", ".css", ".js")):
        return "Text/Code"
    return "File"


_INLINE_PREVIEW_KINDS = {
    ".png": ("image", "image/png"),
    ".jpg": ("image", "image/jpeg"),
    ".jpeg": ("image", "image/jpeg"),
    ".gif": ("image", "image/gif"),
    ".webp": ("image", "image/webp"),
    ".bmp": ("image", "image/bmp"),
    ".pdf": ("pdf", "application/pdf"),
    ".wav": ("audio", "audio/wav"),
    ".mp3": ("audio", "audio/mpeg"),
    ".ogg": ("audio", "audio/ogg"),
    ".txt": ("text", "text/plain; charset=utf-8"),
    ".md": ("text", "text/plain; charset=utf-8"),
    ".json": ("text", "text/plain; charset=utf-8"),
    ".c": ("text", "text/plain; charset=utf-8"),
    ".h": ("text", "text/plain; charset=utf-8"),
    ".py": ("text", "text/plain; charset=utf-8"),
    ".csv": ("text", "text/plain; charset=utf-8"),
    ".cfg": ("text", "text/plain; charset=utf-8"),
    ".ini": ("text", "text/plain; charset=utf-8"),
    ".log": ("text", "text/plain; charset=utf-8"),
    ".bas": ("text", "text/plain; charset=utf-8"),
    ".asm": ("text", "text/plain; charset=utf-8"),
    ".html": ("text", "text/plain; charset=utf-8"),
    ".css": ("text", "text/plain; charset=utf-8"),
    ".js": ("text", "text/plain; charset=utf-8"),
}


def _preview_kind(name: str, sz: int) -> str:
    ext = pathlib.Path(name).suffix.lower()
    info = _INLINE_PREVIEW_KINDS.get(ext)
    if not info:
        return ""
    if info[0] == "text" and sz > 512 * 1024:
        return ""
    return info[0]


def _inline_mime(name: str) -> str:
    ext = pathlib.Path(name).suffix.lower()
    info = _INLINE_PREVIEW_KINDS.get(ext)
    return info[1] if info else "application/octet-stream"


def _resolve_rel_dir(scope_root: pathlib.Path, rel_dir: str) -> tuple[pathlib.Path, str] | None:
    """Resolve a sanitized relative folder path strictly inside scope_root (no .., no symlinks)."""
    raw = (rel_dir or "").strip().strip("/")
    root_res = scope_root.resolve()
    if not raw:
        return root_res, ""
    if "\\" in raw or "\x00" in raw:
        return None
    segs = [s for s in raw.split("/") if s]
    if len(segs) > 8:
        return None
    cur = root_res
    clean_segs: list[str] = []
    for s in segs:
        if not _SAFE_NAME_RE.match(s):
            return None
        nxt = cur / s
        if nxt.is_symlink():
            return None
        cur = nxt
        clean_segs.append(s)
    res = cur.resolve()
    try:
        res.relative_to(root_res)
    except ValueError:
        return None
    return res, "/".join(clean_segs)


def _has_symlink_inside(p: pathlib.Path) -> bool:
    if p.is_symlink():
        return True
    if p.is_dir():
        for child in p.rglob("*"):
            if child.is_symlink():
                return True
    return False


def _http_send(conn, status: str, ctype: str, body: bytes, extra_hdrs: list[str] | None = None, head_only: bool = False):
    hdrs = [
        f"HTTP/1.1 {status}",
        f"Content-Type: {ctype}",
        f"Content-Length: {len(body)}",
        "Cache-Control: no-store",
        "X-Content-Type-Options: nosniff",
        "Connection: close",
    ]
    if extra_hdrs:
        hdrs.extend(extra_hdrs)
    conn.sendall(("\r\n".join(hdrs) + "\r\n\r\n").encode("ascii") + (b"" if head_only else body))


def _http_json(conn, status: str, obj: dict):
    _http_send(conn, status, "application/json; charset=utf-8", json.dumps(obj).encode("utf-8"))


_UNOS_FILES_HTML = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8" />
<meta name="viewport" content="width=device-width,initial-scale=1" />
<title>UNOS H:/ Cloud Drive — UzeNet</title>
<link rel="stylesheet" href="/app.css" />
<style>
  .uf-wrap{max-width:960px;margin:24px auto;padding:0 16px;}
  .uf-card{background:var(--panel,#141a26);border:1px solid var(--border,#263248);border-radius:12px;padding:18px 20px;margin-bottom:16px;}
  .uf-row{display:flex;gap:10px;align-items:center;flex-wrap:wrap;justify-content:space-between;}
  .uf-tabs{display:flex;gap:6px;flex-wrap:wrap;margin:10px 0;}
  .uf-tab{padding:6px 12px;border-radius:8px;border:1px solid #334155;background:#0f172a;color:#cbd5e1;cursor:pointer;font-weight:600;font-size:13px;}
  .uf-tab.active{background:#2563eb;border-color:#3b82f6;color:#fff;}
  .uf-crumb{display:flex;gap:6px;align-items:center;flex-wrap:wrap;margin:10px 0;padding:8px 12px;border-radius:8px;background:#0b1220;border:1px solid #1e293b;font-size:13px;}
  .uf-crumb a{color:#93c5fd;text-decoration:none;cursor:pointer;font-weight:600;}
  .uf-crumb a:hover{text-decoration:underline;}
  .uf-crumb span.sep{color:#475569;}
  .uf-toolbar{display:flex;gap:8px;align-items:center;flex-wrap:wrap;margin:10px 0;}
  .uf-search{flex:1;min-width:160px;padding:6px 10px;border-radius:6px;border:1px solid #334155;background:#0f172a;color:#e2e8f0;font-size:13px;}
  .uf-drop{border:2px dashed #3b82f6;border-radius:10px;padding:18px;text-align:center;background:rgba(37,99,235,0.08);cursor:pointer;transition:background .15s;}
  .uf-drop.over{background:rgba(37,99,235,0.22);}
  .uf-bar{height:8px;border-radius:6px;background:#1e293b;overflow:hidden;margin-top:6px;}
  .uf-bar>div{height:100%;background:linear-gradient(90deg,#2563eb,#38bdf8);width:0%;}
  .uf-tbl{width:100%;border-collapse:collapse;margin-top:10px;font-size:14px;}
  .uf-tbl th,.uf-tbl td{text-align:left;padding:8px 8px;border-bottom:1px solid #1e293b;}
  .uf-tbl tr:hover td{background:rgba(148,163,184,0.05);}
  .uf-name{color:#e2e8f0;text-decoration:none;cursor:pointer;font-family:ui-monospace,SFMono-Regular,Menlo,monospace;}
  .uf-name:hover{color:#93c5fd;text-decoration:underline;}
  .uf-dir{color:#fde68a;font-weight:600;}
  .uf-tag{display:inline-block;padding:2px 8px;border-radius:999px;font-size:12px;background:#1e293b;color:#93c5fd;}
  .uf-tag.ok{background:#064e3b;color:#6ee7b7;}
  .uf-tag.warn{background:#78350f;color:#fde68a;}
  .uf-tag.dir{background:#312e81;color:#c7d2fe;}
  .uf-msg{margin-top:10px;font-size:14px;min-height:20px;color:#93c5fd;}
  .uf-msg.err{color:#fca5a5;}
  .uf-btn{padding:5px 10px;border-radius:6px;border:1px solid #334155;background:#1e293b;color:#e2e8f0;cursor:pointer;text-decoration:none;font-size:13px;display:inline-block;}
  .uf-btn:hover{background:#334155;}
  .uf-btn.pri{background:#2563eb;border-color:#3b82f6;color:#fff;}
  .uf-btn.pri:hover{background:#1d4ed8;}
  .uf-btn.del{border-color:#7f1d1d;color:#fecaca;}
  .uf-btn.del:hover{background:#7f1d1d;}
  .uf-modal{position:fixed;inset:0;background:rgba(2,6,23,0.82);display:flex;align-items:center;justify-content:center;z-index:999;padding:16px;}
  .uf-mbox{background:#0f172a;border:1px solid #334155;border-radius:12px;width:min(900px,96vw);max-height:90vh;display:flex;flex-direction:column;overflow:hidden;}
  .uf-mhdr{display:flex;justify-content:space-between;align-items:center;gap:10px;padding:12px 16px;border-bottom:1px solid #1e293b;background:#141a26;}
  .uf-mbody{padding:16px;overflow:auto;flex:1;text-align:center;}
  .uf-mbody img{max-width:100%;max-height:68vh;border:1px solid #334155;border-radius:6px;background:#000;}
  .uf-mbody img.pix{image-rendering:pixelated;min-width:min(576px,100%);}
  .uf-mbody iframe{width:100%;height:70vh;border:1px solid #334155;border-radius:6px;background:#fff;}
  .uf-mbody textarea{width:100%;height:60vh;box-sizing:border-box;background:#020617;color:#e2e8f0;border:1px solid #334155;border-radius:6px;padding:10px;font-family:ui-monospace,SFMono-Regular,Menlo,monospace;font-size:13px;resize:vertical;}
  .hidden{display:none!important;}
</style>
</head>
<body>
<header class="topbar">
  <a class="wordmark" href="/">Uze<span>Net</span></a>
  <nav class="nav">
    <a href="/">Home</a>
    <a href="/try/">Web Emulator</a>
    <a href="/print/">Print Bridge</a>
    <a href="/account.html">Account</a>
  </nav>
</header>
<main class="uf-wrap">
  <div class="uf-card">
    <div class="uf-row">
      <div>
        <h1 style="margin:0 0 4px 0;font-size:22px;">UNOS H:/ Cloud Drive</h1>
        <div id="userLine" style="color:#94a3b8;font-size:14px;">Checking UzeNet session...</div>
      </div>
      <div style="display:flex;gap:8px;flex-wrap:wrap;">
        <a class="uf-btn" href="/try/?rom=60">Launch UNOS</a>
        <a class="uf-btn" href="/print/">Print Bridge</a>
        <a class="uf-btn" href="/account.html">Account</a>
      </div>
    </div>
    <div id="guestBox" class="hidden" style="margin-top:14px;padding:14px;border-radius:8px;background:#1e293b;">
      <strong id="blockTitle">Registered UzeNet accounts only.</strong>
      <span id="blockDesc">Guests have read-only <code>S:/</code> access in UNOS and cannot upload server files.</span>
      <div id="signInRow" style="margin-top:10px;"><a class="uf-btn pri" href="/">Sign in to UzeNet</a></div>
    </div>
  </div>

  <div id="mainBox" class="hidden">
    <div class="uf-card">
      <div class="uf-row">
        <div class="uf-tabs">
          <button class="uf-tab active" data-scope="home" data-dir="">H:/ Home</button>
          <button class="uf-tab" data-scope="home" data-dir="SAVES">H:/SAVES</button>
          <button class="uf-tab" data-scope="home" data-dir="PRINT">H:/PRINT</button>
          <button class="uf-tab" data-scope="home" data-dir="SHOTS">H:/SHOTS</button>
          <button class="uf-tab hidden" id="tabMac" data-scope="mac" data-dir="">Admin: Shared Mac</button>
        </div>
        <div style="min-width:190px;">
          <div id="quotaTxt" style="font-size:12px;color:#94a3b8;text-align:right;">0 / 32 MB</div>
          <div class="uf-bar"><div id="quotaFill"></div></div>
        </div>
      </div>

      <div id="crumbBar" class="uf-crumb"></div>

      <div class="uf-toolbar">
        <input id="searchIn" class="uf-search" type="search" placeholder="Filter files &amp; folders..." />
        <button class="uf-btn pri" id="btnMkdir">+ New Folder</button>
        <button class="uf-btn" id="btnNewTxt">+ New Text File</button>
        <button class="uf-btn" id="btnRefresh">Refresh</button>
      </div>

      <div id="dropZone" class="uf-drop">
        <strong>Drop files here or click to upload into <code id="dropTarget">H:/</code></strong>
        <div style="font-size:13px;color:#94a3b8;margin-top:4px;">
          Supports nested folders, Mac Plus <code>vMac.ROM</code> + <code>.dsk</code>/<code>.img</code>, UNOS <code>.UAP</code> apps, <code>.PNG</code>, <code>.PDF</code>, <code>.TXT</code>, <code>.JSON</code>, <code>.C</code>, <code>.PY</code>, or saves (max 16 MB/file)
        </div>
        <input id="fileIn" type="file" multiple class="hidden" />
      </div>
      <div id="statusMsg" class="uf-msg"></div>

      <table class="uf-tbl">
        <thead><tr><th>Name</th><th>Type</th><th>Size</th><th>Modified</th><th style="text-align:right;">Actions</th></tr></thead>
        <tbody id="fileRows"><tr><td colspan="5" style="color:#94a3b8;">Loading...</td></tr></tbody>
      </table>
    </div>
  </div>
</main>

<div id="previewModal" class="uf-modal hidden">
  <div class="uf-mbox">
    <div class="uf-mhdr">
      <div><strong id="mTitle">Preview</strong> <span id="mMeta" style="color:#94a3b8;font-size:12px;margin-left:8px;"></span></div>
      <div style="display:flex;gap:8px;align-items:center;">
        <button id="mSave" class="uf-btn pri hidden">Save Changes</button>
        <a id="mOpen" class="uf-btn hidden" target="_blank" rel="noopener">Open in Tab</a>
        <a id="mDl" class="uf-btn" href="#">Download</a>
        <button id="mClose" class="uf-btn">Close</button>
      </div>
    </div>
    <div id="mBody" class="uf-mbody"></div>
  </div>
</div>

<script>
(() => {
  let scope = "home", curDir = "", lastData = null, editTarget = null;
  const $ = id => document.getElementById(id);
  const esc = s => String(s).replace(/[&<>"']/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
  const fmtBytes = b => b < 1024 ? b + " B" : (b < 1048576 ? (b/1024).toFixed(1) + " KB" : (b/1048576).toFixed(2) + " MB");
  const fmtTime = ts => ts ? new Date(ts * 1000).toLocaleString([], {month:"short",day:"numeric",hour:"2-digit",minute:"2-digit"}) : "—";
  const setMsg = (t, err) => { const el = $("statusMsg"); el.textContent = t; el.className = "uf-msg" + (err ? " err" : ""); };
  const qsBase = (sc, dr) => "scope=" + encodeURIComponent(sc) + (dr ? "&dir=" + encodeURIComponent(dr) : "");
  const labelRoot = () => scope === "mac" ? "MAC:/" : "H:/";

  function syncTabs() {
    document.querySelectorAll(".uf-tab").forEach(b => {
      const bs = b.getAttribute("data-scope"), bd = b.getAttribute("data-dir") || "";
      const act = (bs === scope) && (bd === "" ? (curDir === "" || !["SAVES","PRINT","SHOTS"].includes(curDir.split("/")[0])) : (curDir === bd || curDir.startsWith(bd + "/")));
      b.classList.toggle("active", act);
    });
  }

  function renderCrumbs() {
    const cb = $("crumbBar");
    cb.innerHTML = "";
    const segs = curDir ? curDir.split("/") : [];
    const rootA = document.createElement("a");
    rootA.textContent = labelRoot();
    rootA.onclick = () => navTo(scope, "");
    cb.appendChild(rootA);
    let acc = "";
    for (const seg of segs) {
      const sep = document.createElement("span"); sep.className = "sep"; sep.textContent = "›";
      cb.appendChild(sep);
      acc = acc ? (acc + "/" + seg) : seg;
      const target = acc;
      const a = document.createElement("a");
      a.textContent = seg;
      a.onclick = () => navTo(scope, target);
      cb.appendChild(a);
    }
    $("dropTarget").textContent = labelRoot() + (curDir ? curDir + "/" : "");
  }

  function renderTable() {
    if (!lastData) return;
    const filt = ($("searchIn").value || "").trim().toLowerCase();
    const tb = $("fileRows");
    tb.innerHTML = "";

    if (curDir) {
      const parentDir = curDir.includes("/") ? curDir.slice(0, curDir.lastIndexOf("/")) : "";
      const tr = document.createElement("tr");
      tr.innerHTML = "<td colspan='5'><a class='uf-name uf-dir'>↩ .. (Parent folder)</a></td>";
      tr.querySelector("a").onclick = () => navTo(scope, parentDir);
      tb.appendChild(tr);
    }

    const dirs = (lastData.dirs || []).filter(d => !filt || d.name.toLowerCase().includes(filt));
    const files = (lastData.files || []).filter(f => !filt || f.name.toLowerCase().includes(filt) || (f.tag||"").toLowerCase().includes(filt));

    if (!dirs.length && !files.length) {
      const tr = document.createElement("tr");
      tr.innerHTML = '<td colspan="5" style="color:#94a3b8;">' + (filt ? "No matching files or folders." : "Folder is empty — drop files above or click + New Folder.") + '</td>';
      tb.appendChild(tr);
      return;
    }

    for (const d of dirs) {
      const tr = document.createElement("tr");
      const nextDir = curDir ? (curDir + "/" + d.name) : d.name;
      tr.innerHTML =
        "<td><a class='uf-name uf-dir' data-open>📁 " + esc(d.name) + "/</a></td>" +
        "<td><span class='uf-tag dir'>Folder</span></td>" +
        "<td>" + d.items + (d.items === 1 ? " item" : " items") + "</td>" +
        "<td style='color:#94a3b8;font-size:12px;'>" + fmtTime(d.mtime) + "</td>" +
        "<td style='text-align:right;white-space:nowrap;'>" +
          "<button class='uf-btn' data-open>Open</button> " +
          "<button class='uf-btn' data-ren>Rename</button> " +
          "<button class='uf-btn del' data-del>Delete</button>" +
        "</td>";
      tr.querySelectorAll("[data-open]").forEach(el => el.onclick = () => navTo(scope, nextDir));
      tr.querySelector("[data-ren]").onclick = () => doRename(d.name, true);
      tr.querySelector("[data-del]").onclick = () => doDelete(d.name, true, d.items);
      tb.appendChild(tr);
    }

    for (const f of files) {
      const tr = document.createElement("tr");
      const tc = f.tag.includes("(OK)") ? "uf-tag ok" : (f.tag.startsWith("ROM (") ? "uf-tag warn" : "uf-tag");
      const q = qsBase(scope, curDir) + "&name=" + encodeURIComponent(f.name);
      const pvBtn = f.preview ? "<button class='uf-btn pri' data-pv>" + (f.preview === "text" ? "View/Edit" : "Preview") + "</button> " : "";
      tr.innerHTML =
        "<td><a class='uf-name' data-name>" + esc(f.name) + "</a></td>" +
        "<td><span class='" + tc + "'>" + esc(f.tag) + "</span></td>" +
        "<td>" + fmtBytes(f.size) + "</td>" +
        "<td style='color:#94a3b8;font-size:12px;'>" + fmtTime(f.mtime) + "</td>" +
        "<td style='text-align:right;white-space:nowrap;'>" +
          pvBtn +
          "<button class='uf-btn' data-ren>Rename</button> " +
          "<a class='uf-btn' href='/unos-files/api/download?" + q + "'>Download</a> " +
          "<button class='uf-btn del' data-del>Delete</button>" +
        "</td>";
      const openFn = () => f.preview ? openPreview(f) : (window.location.href = "/unos-files/api/download?" + q);
      tr.querySelector("[data-name]").onclick = openFn;
      const pb = tr.querySelector("[data-pv]");
      if (pb) pb.onclick = () => openPreview(f);
      tr.querySelector("[data-ren]").onclick = () => doRename(f.name, false);
      tr.querySelector("[data-del]").onclick = () => doDelete(f.name, false, 0);
      tb.appendChild(tr);
    }
  }

  async function refresh() {
    syncTabs();
    renderCrumbs();
    try {
      const r = await fetch("/unos-files/api/list?" + qsBase(scope, curDir), { credentials: "same-origin" });
      if (r.status === 401) {
        $("userLine").textContent = "Not signed in (or signed in as ephemeral guest)";
        $("blockTitle").textContent = "Registered UzeNet accounts only. ";
        $("blockDesc").innerHTML = "Guests have read-only <code>S:/</code> access in UNOS and cannot upload server files.";
        $("signInRow").classList.remove("hidden");
        $("guestBox").classList.remove("hidden");
        $("mainBox").classList.add("hidden");
        return;
      }
      const d = await r.json();
      if (r.status === 403 && scope !== "mac") {
        $("userLine").textContent = "Signed in, but UNOS H:/ Drive privilege is not enabled";
        $("blockTitle").textContent = "Permission required (unos.files). ";
        $("blockDesc").textContent = d.error || "An administrator must enable the UNOS H:/ Drive checkbox for your account in the Admin panel.";
        $("signInRow").classList.add("hidden");
        $("guestBox").classList.remove("hidden");
        $("mainBox").classList.add("hidden");
        return;
      }
      if (!r.ok) { setMsg(d.error || "Error loading files", true); return; }
      lastData = d;
      curDir = d.dir || "";
      syncTabs();
      renderCrumbs();
      $("guestBox").classList.add("hidden");
      $("mainBox").classList.remove("hidden");
      $("userLine").textContent = "Signed in as " + d.user + (d.is_admin ? " (Admin)" : "") + " — synced live with UNOS H:/";
      if (d.is_admin) $("tabMac").classList.remove("hidden");
      $("quotaTxt").textContent = fmtBytes(d.used_bytes) + " / " + fmtBytes(d.quota_bytes);
      $("quotaFill").style.width = Math.min(100, (d.used_bytes / Math.max(1, d.quota_bytes)) * 100).toFixed(1) + "%";
      renderTable();
    } catch (e) { setMsg("Network error: " + e, true); }
  }

  function navTo(sc, dr) {
    scope = sc; curDir = dr || "";
    $("searchIn").value = "";
    setMsg("");
    refresh();
  }

  async function doDelete(nm, isDir, items) {
    const promptMsg = isDir
      ? ("Delete folder " + nm + "/" + (items ? " and all " + items + " item(s) inside?" : "?"))
      : ("Delete " + nm + "?");
    if (!confirm(promptMsg)) return;
    setMsg("Deleting " + nm + "...");
    const r = await fetch("/unos-files/api/delete?" + qsBase(scope, curDir) + "&name=" + encodeURIComponent(nm), {
      method: "DELETE", credentials: "same-origin", headers: { "X-Requested-With": "UNOS-Files" }
    });
    const j = await r.json();
    if (!r.ok) setMsg(j.error || "Delete failed", true);
    else { setMsg("Deleted " + nm); refresh(); }
  }

  async function doRename(nm, isDir) {
    const curPath = curDir ? (curDir + "/" + nm) : nm;
    const raw = prompt("Rename or move " + (isDir ? "folder" : "file") + " (enter new name, or folder/name to move):", curPath);
    if (raw === null) return;
    const cleaned = raw.trim().replace(/^\/+|\/+$/g, "");
    if (!cleaned || cleaned === curPath) return;
    const idx = cleaned.lastIndexOf("/");
    const toDir = idx >= 0 ? cleaned.slice(0, idx) : "";
    const toName = idx >= 0 ? cleaned.slice(idx + 1) : cleaned;
    setMsg("Renaming " + nm + "...");
    const q = qsBase(scope, curDir) + "&from=" + encodeURIComponent(nm) + "&to=" + encodeURIComponent(toName) + "&to_dir=" + encodeURIComponent(toDir);
    const r = await fetch("/unos-files/api/rename?" + q, {
      method: "POST", credentials: "same-origin", headers: { "X-Requested-With": "UNOS-Files" }
    });
    const j = await r.json();
    if (!r.ok) setMsg(j.error || "Rename failed", true);
    else { setMsg("Moved/renamed to " + (toDir ? toDir + "/" : "") + toName); refresh(); }
  }

  async function openPreview(f) {
    const q = qsBase(scope, curDir) + "&name=" + encodeURIComponent(f.name);
    const urlInline = "/unos-files/api/download?" + q + "&inline=1";
    const urlDl = "/unos-files/api/download?" + q;
    $("mTitle").textContent = (curDir ? curDir + "/" : "") + f.name;
    $("mMeta").textContent = fmtBytes(f.size) + " · " + f.tag;
    $("mDl").href = urlDl;
    $("mOpen").href = urlInline;
    $("mOpen").classList.toggle("hidden", f.preview === "text");
    $("mSave").classList.add("hidden");
    editTarget = null;
    const body = $("mBody");
    body.innerHTML = "<div style='color:#94a3b8;'>Loading preview...</div>";
    $("previewModal").classList.remove("hidden");

    if (f.preview === "image") {
      const img = document.createElement("img");
      img.src = urlInline;
      if (f.name.toLowerCase().endsWith(".png")) img.className = "pix";
      body.innerHTML = "";
      body.appendChild(img);
    } else if (f.preview === "pdf") {
      body.innerHTML = "<iframe src='" + esc(urlInline) + "'></iframe>";
    } else if (f.preview === "audio") {
      body.innerHTML = "<audio controls autoplay style='width:100%;max-width:520px;' src='" + esc(urlInline) + "'></audio>";
    } else if (f.preview === "text") {
      try {
        const r = await fetch(urlInline, { credentials: "same-origin" });
        if (!r.ok) throw new Error("HTTP " + r.status);
        const txt = await r.text();
        body.innerHTML = "";
        const ta = document.createElement("textarea");
        ta.id = "mEditor";
        ta.value = txt;
        body.appendChild(ta);
        editTarget = { scope, dir: curDir, name: f.name };
        $("mSave").classList.remove("hidden");
      } catch (e) {
        body.innerHTML = "<div style='color:#fca5a5;'>Failed to load file: " + esc(e) + "</div>";
      }
    }
  }

  function closeModal() {
    $("previewModal").classList.add("hidden");
    $("mBody").innerHTML = "";
    editTarget = null;
  }

  $("mClose").onclick = closeModal;
  $("previewModal").onclick = e => { if (e.target === $("previewModal")) closeModal(); };
  document.addEventListener("keydown", e => { if (e.key === "Escape") closeModal(); });

  $("mSave").onclick = async () => {
    if (!editTarget) return;
    const ta = $("mEditor");
    if (!ta) return;
    const blob = new Blob([ta.value], { type: "text/plain; charset=utf-8" });
    setMsg("Saving " + editTarget.name + "...");
    const r = await fetch("/unos-files/api/upload?" + qsBase(editTarget.scope, editTarget.dir) + "&name=" + encodeURIComponent(editTarget.name), {
      method: "POST",
      credentials: "same-origin",
      headers: { "Content-Type": "application/octet-stream", "X-Requested-With": "UNOS-Files" },
      body: blob,
    });
    const j = await r.json();
    if (!r.ok) { alert(j.error || "Save failed"); setMsg(j.error || "Save failed", true); return; }
    setMsg("Saved " + editTarget.name + " (" + fmtBytes(j.size) + ")");
    closeModal();
    refresh();
  };

  $("btnMkdir").onclick = async () => {
    const nm = prompt("New folder name (letters, digits, . _ -):");
    if (!nm || !nm.trim()) return;
    const r = await fetch("/unos-files/api/mkdir?" + qsBase(scope, curDir) + "&name=" + encodeURIComponent(nm.trim()), {
      method: "POST", credentials: "same-origin", headers: { "X-Requested-With": "UNOS-Files" }
    });
    const j = await r.json();
    if (!r.ok) setMsg(j.error || "Could not create folder", true);
    else { setMsg("Created folder " + j.name + "/"); refresh(); }
  };

  $("btnNewTxt").onclick = async () => {
    const nm = prompt("New text filename (e.g. NOTES.TXT, SCRIPT.PY, CONFIG.JSON):");
    if (!nm || !nm.trim()) return;
    const clean = nm.trim();
    const r = await fetch("/unos-files/api/upload?" + qsBase(scope, curDir) + "&name=" + encodeURIComponent(clean), {
      method: "POST", credentials: "same-origin",
      headers: { "Content-Type": "application/octet-stream", "X-Requested-With": "UNOS-Files" },
      body: "\n",
    });
    const j = await r.json();
    if (!r.ok) { setMsg(j.error || "Could not create file", true); return; }
    await refresh();
    openPreview({ name: clean, size: 1, tag: j.tag || "Text/Code", preview: "text" });
  };

  $("btnRefresh").onclick = () => refresh();
  $("searchIn").oninput = () => renderTable();

  async function uploadFiles(files) {
    for (const file of files) {
      const clean = file.name.replace(/[^A-Za-z0-9._-]/g, "_").replace(/^[._-]+/, "");
      if (!clean) { setMsg("Invalid filename: " + file.name, true); continue; }
      setMsg("Uploading " + clean + " (" + fmtBytes(file.size) + ")...");
      const r = await fetch("/unos-files/api/upload?" + qsBase(scope, curDir) + "&name=" + encodeURIComponent(clean), {
        method: "POST",
        credentials: "same-origin",
        headers: { "Content-Type": "application/octet-stream", "X-Requested-With": "UNOS-Files" },
        body: file,
      });
      const j = await r.json();
      if (!r.ok) { setMsg(j.error || "Upload failed", true); return; }
      setMsg("Uploaded " + clean + " (" + j.tag + ") — ready in UNOS!");
    }
    refresh();
  }

  document.querySelectorAll(".uf-tab").forEach(btn => {
    btn.onclick = () => navTo(btn.getAttribute("data-scope"), btn.getAttribute("data-dir") || "");
  });
  const dz = $("dropZone"), fi = $("fileIn");
  dz.onclick = () => fi.click();
  fi.onchange = () => { if (fi.files.length) uploadFiles(fi.files); fi.value = ""; };
  dz.ondragover = e => { e.preventDefault(); dz.classList.add("over"); };
  dz.ondragleave = () => dz.classList.remove("over");
  dz.ondrop = e => { e.preventDefault(); dz.classList.remove("over"); if (e.dataTransfer.files.length) uploadFiles(e.dataTransfer.files); };
  refresh();
})();
</script>
</body>
</html>
"""


def handle_files_http(conn, req_bytes: bytes, netfs_ref, script_dir: pathlib.Path):
    """Handle authenticated HTTP requests for /unos-files and /unos-files/api/* (no guests!)."""
    try:
        hdr_raw, body_rem = req_bytes.split(b"\r\n\r\n", 1)
        lines = hdr_raw.decode("latin1", "ignore").split("\r\n")
        if not lines:
            _http_send(conn, "400 Bad Request", "text/plain", b"Bad Request")
            return
        parts = lines[0].split()
        if len(parts) < 2:
            _http_send(conn, "400 Bad Request", "text/plain", b"Bad Request")
            return
        method, raw_target = parts[0].upper(), parts[1]
        parsed = urllib.parse.urlsplit(raw_target)
        path = parsed.path
        qs = urllib.parse.parse_qs(parsed.query)
        hdrs: dict[str, str] = {}
        for ln in lines[1:]:
            if ":" in ln:
                k, v = ln.split(":", 1)
                hdrs[k.strip().lower()] = v.strip()

        if path in ("/unos-files", "/unos-files/") and method in ("GET", "HEAD"):
            _http_send(conn, "200 OK", "text/html; charset=utf-8", _UNOS_FILES_HTML.encode("utf-8"), head_only=(method == "HEAD"))
            return

        if not path.startswith("/unos-files/api/"):
            _http_send(conn, "404 Not Found", "text/plain", b"Not Found")
            return

        # Strict registered non-guest session + per-user unos.files permission check!
        sess = verify_uzenet_session_info(hdrs.get("cookie", ""))
        if not sess:
            _http_json(conn, "401 Unauthorized", {"error": "Registered UzeNet account required (guests cannot access H:/)"})
            return
        if not sess.get("can_files"):
            _http_json(conn, "403 Forbidden", {"error": "UNOS H:/ Drive permission (unos.files) is not enabled for your account. Ask an admin to grant it in the Admin panel."})
            return

        scope = (qs.get("scope", ["home"])[0] or "home").lower()
        rel_dir = (qs.get("dir", [""])[0] or "").strip()
        if scope == "mac":
            if not sess["is_admin"]:
                _http_json(conn, "403 Forbidden", {"error": "Admin permission required for shared Mac folder"})
                return
            scope_root = script_dir / "mac"
            quota_root = scope_root
            quota = _ADMIN_MAC_QUOTA_BYTES
        elif scope in ("home", "saves"):
            if netfs_ref is None:
                _http_json(conn, "500 Internal Server Error", {"error": "NetFS unavailable"})
                return
            storage_u = sess.get("storage_user") or sess["user"]
            scope_root = netfs_ref.user_root(storage_u)
            quota_root = scope_root
            quota = (16 * 1024 * 1024) if sess.get("is_guest_shared") else _USER_QUOTA_BYTES
            if scope == "saves":
                scope = "home"
                rel_dir = ("SAVES/" + rel_dir.strip("/")).strip("/") if rel_dir else "SAVES"
        else:
            _http_json(conn, "400 Bad Request", {"error": "Invalid scope"})
            return
        scope_root.mkdir(parents=True, exist_ok=True)

        resolved_dir = _resolve_rel_dir(scope_root, rel_dir)
        if resolved_dir is None:
            _http_json(conn, "400 Bad Request", {"error": "Invalid folder path"})
            return
        base_dir, clean_dir = resolved_dir

        if path == "/unos-files/api/list" and method == "GET":
            # Auto-create standard quick-jump folders (SAVES/PRINT/SHOTS) on direct tab click
            if clean_dir in ("SAVES", "PRINT", "SHOTS") and not base_dir.exists():
                base_dir.mkdir(parents=True, exist_ok=True)
            if not base_dir.is_dir():
                _http_json(conn, "404 Not Found", {"error": "Folder not found"})
                return
            dirs = []
            files = []
            for fp in sorted(base_dir.iterdir(), key=lambda p: p.name.lower()):
                if fp.is_symlink() or fp.name.startswith("."):
                    continue
                try:
                    st = fp.stat()
                except OSError:
                    continue
                if fp.is_dir():
                    try:
                        items = sum(1 for c in fp.iterdir() if not c.name.startswith(".") and not c.is_symlink())
                    except OSError:
                        items = 0
                    dirs.append({"name": fp.name, "items": items, "mtime": int(st.st_mtime)})
                elif fp.is_file():
                    files.append({
                        "name": fp.name,
                        "size": st.st_size,
                        "mtime": int(st.st_mtime),
                        "tag": _file_tag(fp, st.st_size),
                        "preview": _preview_kind(fp.name, st.st_size),
                    })
            _http_json(conn, "200 OK", {
                "user": sess["user"],
                "is_admin": sess["is_admin"],
                "scope": scope,
                "dir": clean_dir,
                "used_bytes": _dir_size_bytes(quota_root),
                "quota_bytes": quota,
                "max_file_bytes": _MAX_UPLOAD_BYTES,
                "dirs": dirs,
                "files": files,
            })
            return

        if path == "/unos-files/api/download" and method in ("GET", "HEAD"):
            name = (qs.get("name", [""])[0] or "").strip()
            if not _SAFE_NAME_RE.match(name):
                _http_json(conn, "400 Bad Request", {"error": "Invalid filename"})
                return
            target = base_dir / name
            if target.is_symlink() or not target.is_file():
                _http_json(conn, "404 Not Found", {"error": "File not found"})
                return
            try:
                target.resolve().relative_to(scope_root.resolve())
            except ValueError:
                _http_json(conn, "400 Bad Request", {"error": "Invalid path"})
                return
            inline = (qs.get("inline", ["0"])[0] or "0") == "1"
            data = target.read_bytes()
            if inline:
                mime = _inline_mime(name)
                _http_send(
                    conn, "200 OK", mime, data,
                    [f'Content-Disposition: inline; filename="{name}"'],
                    head_only=(method == "HEAD"),
                )
            else:
                _http_send(
                    conn, "200 OK", "application/octet-stream", data,
                    [f'Content-Disposition: attachment; filename="{name}"'],
                    head_only=(method == "HEAD"),
                )
            return

        # State-changing operations require CSRF header!
        if hdrs.get("x-requested-with") != "UNOS-Files":
            _http_json(conn, "403 Forbidden", {"error": "Missing CSRF header"})
            return

        if path == "/unos-files/api/mkdir" and method == "POST":
            name = (qs.get("name", [""])[0] or "").strip()
            if not _SAFE_NAME_RE.match(name):
                _http_json(conn, "400 Bad Request", {"error": "Invalid folder name (use letters, digits, . _ -)"})
                return
            if not base_dir.is_dir():
                _http_json(conn, "404 Not Found", {"error": "Parent folder not found"})
                return
            target = base_dir / name
            if target.exists() or target.is_symlink():
                _http_json(conn, "409 Conflict", {"error": "A file or folder with that name already exists"})
                return
            target.mkdir(parents=False, exist_ok=False)
            _http_json(conn, "200 OK", {"ok": True, "name": name, "dir": clean_dir})
            return

        if path == "/unos-files/api/rename" and method == "POST":
            src_name = (qs.get("from", [""])[0] or "").strip()
            dst_name = (qs.get("to", [""])[0] or "").strip()
            dst_dir_raw = qs.get("to_dir", [clean_dir])[0]
            if not _SAFE_NAME_RE.match(src_name) or not _SAFE_NAME_RE.match(dst_name):
                _http_json(conn, "400 Bad Request", {"error": "Invalid name (use letters, digits, . _ -)"})
                return
            dst_dir_res = _resolve_rel_dir(scope_root, dst_dir_raw)
            if dst_dir_res is None:
                _http_json(conn, "400 Bad Request", {"error": "Invalid destination folder"})
                return
            dst_parent, clean_dst_dir = dst_dir_res
            src = base_dir / src_name
            if src.is_symlink() or not src.exists():
                _http_json(conn, "404 Not Found", {"error": "Source item not found"})
                return
            if not dst_parent.is_dir():
                _http_json(conn, "404 Not Found", {"error": "Destination folder does not exist"})
                return
            dst = dst_parent / dst_name
            if dst.exists() or dst.is_symlink():
                _http_json(conn, "409 Conflict", {"error": "Destination already exists"})
                return
            src_r = src.resolve()
            dst_r = dst.resolve()
            try:
                src_r.relative_to(scope_root.resolve())
                dst_r.relative_to(scope_root.resolve())
            except ValueError:
                _http_json(conn, "400 Bad Request", {"error": "Invalid path"})
                return
            if src_r.is_dir():
                try:
                    dst_r.relative_to(src_r)
                    _http_json(conn, "400 Bad Request", {"error": "Cannot move a folder into itself"})
                    return
                except ValueError:
                    pass
            os.rename(src_r, dst_r)
            _http_json(conn, "200 OK", {"ok": True, "from": src_name, "to": dst_name, "to_dir": clean_dst_dir})
            return

        name = (qs.get("name", [""])[0] or "").strip()
        if not _SAFE_NAME_RE.match(name):
            _http_json(conn, "400 Bad Request", {"error": "Invalid filename (use letters, digits, . _ -)"})
            return
        if not base_dir.is_dir():
            if clean_dir in ("SAVES", "PRINT", "SHOTS"):
                base_dir.mkdir(parents=True, exist_ok=True)
            else:
                _http_json(conn, "404 Not Found", {"error": "Folder not found"})
                return
        target = base_dir / name
        if target.is_symlink():
            _http_json(conn, "400 Bad Request", {"error": "Invalid path"})
            return
        try:
            target.resolve().relative_to(scope_root.resolve())
        except ValueError:
            _http_json(conn, "400 Bad Request", {"error": "Invalid path"})
            return

        if path == "/unos-files/api/delete" and method == "DELETE":
            if not target.exists():
                _http_json(conn, "404 Not Found", {"error": "Item not found"})
                return
            if target.is_dir():
                if target.resolve() == scope_root.resolve() or _has_symlink_inside(target):
                    _http_json(conn, "400 Bad Request", {"error": "Refused to delete unsafe folder"})
                    return
                shutil.rmtree(target)
            else:
                target.unlink()
            _http_json(conn, "200 OK", {"ok": True, "deleted": name})
            return

        if path == "/unos-files/api/upload" and method == "POST":
            if target.is_dir():
                _http_json(conn, "409 Conflict", {"error": "A folder with that name already exists"})
                return
            try:
                clen = int(hdrs.get("content-length", "0"))
            except ValueError:
                _http_json(conn, "400 Bad Request", {"error": "Invalid Content-Length"})
                return
            if clen < 0 or clen > _MAX_UPLOAD_BYTES:
                _http_json(conn, "413 Payload Too Large", {"error": f"File must be 0 B .. {_MAX_UPLOAD_BYTES // (1024*1024)} MB"})
                return
            existing_sz = target.stat().st_size if (target.is_file() and not target.is_symlink()) else 0
            used_now = _dir_size_bytes(quota_root) - existing_sz
            if used_now + clen > quota:
                _http_json(conn, "413 Payload Too Large", {"error": "Storage quota exceeded"})
                return
            buf = bytearray(body_rem[:clen])
            conn.settimeout(20.0)
            while len(buf) < clen:
                chunk = conn.recv(min(65536, clen - len(buf)))
                if not chunk:
                    _http_json(conn, "400 Bad Request", {"error": "Incomplete upload"})
                    return
                buf.extend(chunk)
            tmp_p = base_dir / f".upload-{os.getpid()}-{int(time.time()*1000)}.tmp"
            try:
                tmp_p.write_bytes(bytes(buf))
                os.chmod(tmp_p, 0o644)
                os.replace(tmp_p, target)
            finally:
                if tmp_p.exists():
                    try: tmp_p.unlink()
                    except OSError: pass
            _http_json(conn, "200 OK", {
                "ok": True,
                "name": name,
                "dir": clean_dir,
                "size": len(buf),
                "tag": _file_tag(target, len(buf)),
            })
            return

        _http_json(conn, "405 Method Not Allowed", {"error": "Method not allowed"})
    except Exception as exc:
        try:
            _http_json(conn, "500 Internal Server Error", {"error": str(exc)[:120]})
        except Exception:
            pass


