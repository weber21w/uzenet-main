#!/usr/bin/env python3
"""UNOS Build 10 Server Services (pure Python stdlib, imported by unos_radio_server.py).

Provides:
  1. Books80Session      — Project Gutenberg E-Book Reader (70,000+ classics via live OPDS search,
                           curated shelf, local H:/BOOKS/*.txt & persistent H:/ bookmarks, 'tui:books')
  2. PodcastSession      — Podcast & Custom RSS/Atom Reader with SSRF-guarded custom URLs,
                           H:/.unos_rss.json persistence & background Stream 1 APU audio ('podcast')
  3. PythonRepl80Session — Sandboxed Python 3 Interactive REPL + Multi-line Script Studio
                           (isolated python3 -I subprocess, AST & builtin sandbox, RLIMITs,
                           H:/PY/ save/load & built-in examples, 'tui:python')
"""
from __future__ import annotations

import collections
import html
import ipaddress
import json
import os
import pathlib
import re
import socket
import subprocess
import sys
import threading
import time
import urllib.parse
import urllib.request
import xml.etree.ElementTree as ET

try:
    import resource
except ImportError:
    resource = None

import unos_services_extra as _usvc2


# =========================================================================
# 1. Project Gutenberg E-Book Reader ('tui:books')
# =========================================================================
_CLASSIC_BOOKS: list[tuple[str, str, str]] = [
    ("1661", "Adventures of Sherlock Holmes",   "Arthur Conan Doyle"),
    ("84",   "Frankenstein",                    "Mary Shelley"),
    ("345",  "Dracula",                         "Bram Stoker"),
    ("35",   "The Time Machine",                "H. G. Wells"),
    ("36",   "The War of the Worlds",           "H. G. Wells"),
    ("11",   "Alice's Adventures in Wonderland","Lewis Carroll"),
    ("164",  "20,000 Leagues Under the Sea",    "Jules Verne"),
    ("120",  "Treasure Island",                 "R. L. Stevenson"),
    ("1342", "Pride and Prejudice",             "Jane Austen"),
    ("2701", "Moby-Dick",                       "Herman Melville"),
    ("1727", "The Odyssey",                     "Homer"),
    ("132",  "The Art of War",                  "Sun Tzu"),
    ("174",  "The Picture of Dorian Gray",      "Oscar Wilde"),
    ("201",  "Flatland",                        "Edwin A. Abbott"),
]

_SMART_TRANS = str.maketrans({
    "\u2018": "'", "\u2019": "'", "\u201c": '"', "\u201d": '"',
    "\u2014": "--", "\u2013": "-", "\u2026": "...", "\u00a0": " ",
})


def _clean_book_text(raw: bytes) -> list[str]:
    txt = raw.decode("utf-8", "ignore").replace("\r\n", "\n").replace("\r", "\n").translate(_SMART_TRANS)
    m_st = re.search(r"\*\*\*\s*START OF (?:THE|THIS) PROJECT GUTENBERG[^\n]*\*\*\*", txt, re.I)
    if m_st:
        txt = txt[m_st.end():]
    m_en = re.search(r"\*\*\*\s*END OF (?:THE|THIS) PROJECT GUTENBERG", txt, re.I)
    if m_en:
        txt = txt[:m_en.start()]
    # Collapse excessive blank lines and wrap cleanly to 76 cols
    out: list[str] = []
    blank = 0
    for para in txt.split("\n\n"):
        p = " ".join(para.split()).strip()
        if not p:
            if blank == 0:
                out.append("")
                blank = 1
            continue
        blank = 0
        out.extend(_usvc2._wrap_text(p, 76))
        out.append("")
    return out or ["(Empty book text)"]


def search_gutenberg_opds(query: str) -> list[tuple[str, str, str]]:
    """Search Project Gutenberg OPDS catalog -> list of (book_id, title, author)."""
    q = query.strip()
    if not q:
        return list(_CLASSIC_BOOKS)
    if q.startswith("#") and q[1:].isdigit():
        return [(q[1:], f"Gutenberg E-Book #{q[1:]}", "Direct ID")]
    url = "https://www.gutenberg.org/ebooks/search.opds/?query=" + urllib.parse.quote(q)
    raw = _usvc2._http_get(url, ttl=300.0, timeout=5.0, ua="UNOS-Books/10.0")
    if not raw:
        return []
    out: list[tuple[str, str, str]] = []
    try:
        root = ET.fromstring(raw)
        ns = {"a": "http://www.w3.org/2005/Atom"}
        for ent in root.findall("a:entry", ns):
            eid = (ent.findtext("a:id", "", ns) or "")
            m = re.search(r"/ebooks/(\d+)", eid)
            if not m:
                for lk in ent.findall("a:link", ns):
                    m2 = re.search(r"/ebooks/(\d+)", lk.attrib.get("href", ""))
                    if m2:
                        m = m2
                        break
            if not m:
                continue
            bid = m.group(1)
            title = (ent.findtext("a:title", "", ns) or f"Book #{bid}").strip()
            author = (ent.findtext("a:author/a:name", "", ns) or "Unknown").strip()
            out.append((bid, title[:48], author[:22]))
            if len(out) >= 14:
                break
    except Exception:
        pass
    return out


class Books80Session(_usvc2.Tui80Base):
    """80-Column Project Gutenberg E-Book Reader with Search & Persistent Bookmarks."""

    LINES_PER_PAGE = 19

    def __init__(self, send_raw_fn, get_user_fn, on_quit_fn, netfs=None):
        super().__init__(send_raw_fn, get_user_fn, on_quit_fn, bg=0x00, fg=0xFF)
        self._netfs = netfs
        self.mode = "shelf"  # "shelf" | "search" | "read" | "goto"
        self.shelf: list[tuple[str, str, str]] = list(_CLASSIC_BOOKS)
        self.sel = 0
        self.search_in = ""
        self.goto_in = ""
        self.book_id = ""
        self.book_title = ""
        self.book_lines: list[str] = []
        self.page = 0
        self.bookmarks: dict[str, int] = {}
        self.status = "Enter: Read  [S] Search 70,000+ Gutenberg Books  [Q] Quit"
        self._load_bookmarks()
        self._scan_local_books()

    def _bm_path(self) -> pathlib.Path | None:
        u = self._user()
        if not u or self._netfs is None:
            return None
        try:
            return self._netfs.user_root(u) / ".unos_books.json"
        except Exception:
            return None

    def _load_bookmarks(self):
        p = self._bm_path()
        if p and p.is_file():
            try:
                d = json.loads(p.read_text(encoding="utf-8", errors="ignore"))
                if isinstance(d, dict):
                    self.bookmarks = {str(k): int(v) for k, v in d.items()}
            except Exception:
                pass

    def _save_bookmarks(self):
        p = self._bm_path()
        if p:
            try:
                p.write_text(json.dumps(self.bookmarks), encoding="utf-8")
            except Exception:
                pass

    def _scan_local_books(self):
        u = self._user()
        if not u or self._netfs is None:
            return
        d = self._netfs.user_root(u) / "BOOKS"
        if d.is_dir():
            for fp in sorted(d.iterdir()):
                if fp.is_file() and fp.suffix.lower() == ".txt":
                    self.shelf.insert(0, ("local:" + fp.name, fp.stem[:44], "H:/BOOKS"))

    def start(self):
        self.render(full=True)

    def _open_book(self, bid: str, title: str):
        self.book_id = bid
        self.book_title = title[:42]
        self.book_lines = ["  Downloading e-book from Project Gutenberg..."]
        self.page = 0
        self.mode = "read"
        self.render(full=True)

        def _fetch():
            raw = None
            if bid.startswith("local:"):
                u = self._user()
                if u and self._netfs is not None:
                    fp = self._netfs.user_root(u) / "BOOKS" / bid[6:]
                    if fp.is_file():
                        raw = fp.read_bytes()
            else:
                for url in (
                    f"https://www.gutenberg.org/cache/epub/{bid}/pg{bid}.txt",
                    f"https://www.gutenberg.org/files/{bid}/{bid}-0.txt",
                    f"https://www.gutenberg.org/files/{bid}/{bid}.txt",
                ):
                    raw = _usvc2._http_get(url, ttl=3600.0, timeout=7.0, ua="UNOS-Books/10.0")
                    if raw and len(raw) > 256:
                        break
            if raw:
                self.book_lines = _clean_book_text(raw)
                tot_pg = max(1, (len(self.book_lines) + self.LINES_PER_PAGE - 1) // self.LINES_PER_PAGE)
                self.page = min(tot_pg - 1, max(0, self.bookmarks.get(bid, 0)))
            else:
                self.book_lines = ["  Could not fetch e-book text from Gutenberg.", "  Press [Esc] to return to the shelf."]
                self.page = 0
            self.render(full=False)

        threading.Thread(target=_fetch, daemon=True).start()

    def render(self, full: bool = False):
        rows = [""] * 23
        if self.mode == "shelf":
            rows[0] = f" PROJECT GUTENBERG E-BOOK LIBRARY  User:{self._uname():<11}  [S]Search [Q]Quit "
            rows[1] = "=" * 80
            rows[2] = "     TITLE                                         AUTHOR              ID"
            rows[3] = "-" * 80
            top = max(0, self.sel - 14)
            for i in range(15):
                idx = top + i
                if idx >= len(self.shelf):
                    break
                bid, tit, aut = self.shelf[idx]
                mark = ">>" if idx == self.sel else "  "
                bm = "*" if bid in self.bookmarks else " "
                rows[4 + i] = f" {mark}{bm} {tit[:44]:<44} {aut[:19]:<19} {bid[:7]}"
            rows[21] = "-" * 80
            rows[22] = f" {self.status[:78]}"
            self._emit_screen(rows, full=full)
            return

        if self.mode == "search":
            rows[0] = " SEARCH PROJECT GUTENBERG (70,000+ FREE E-BOOKS)                              "
            rows[1] = "=" * 80
            rows[5] = f"  Search title/author (or #ID): {self.search_in}_"
            rows[7] = "  Examples: sherlock, jules verne, lovecraft, mark twain, #1661"
            rows[21] = "-" * 80
            rows[22] = " [Enter] Search   [Esc] Cancel"
            self._emit_screen(rows, full=full, cur=(5, min(79, 32 + len(self.search_in))))
            return

        if self.mode == "goto":
            rows[0] = f" JUMP TO PERCENTAGE -- {self.book_title[:52]:<52} "
            rows[1] = "=" * 80
            rows[5] = f"  Enter percent (0-100): {self.goto_in}_"
            rows[21] = "-" * 80
            rows[22] = " [Enter] Jump   [Esc] Cancel"
            self._emit_screen(rows, full=full, cur=(5, min(79, 25 + len(self.goto_in))))
            return

        tot_pg = max(1, (len(self.book_lines) + self.LINES_PER_PAGE - 1) // self.LINES_PER_PAGE)
        pct = int((self.page * 100) / max(1, tot_pg - 1)) if tot_pg > 1 else 100
        rows[0] = f" {self.book_title[:48]:<48}  Pg {self.page + 1:4d}/{tot_pg:<4d} ({pct:3d}%) "
        rows[1] = "-" * 80
        start = self.page * self.LINES_PER_PAGE
        for i in range(self.LINES_PER_PAGE):
            li = start + i
            rows[2 + i] = ("  " + self.book_lines[li][:76]) if li < len(self.book_lines) else ""
        rows[21] = "-" * 80
        rows[22] = " [Space/Right]Next  [Left/B]Prev  [G]Goto%  [Esc/L]Shelf  [Q]Quit (Auto-BM)"
        self._emit_screen(rows, full=full)

    def on_key(self, k: int):
        if self.mode == "search":
            if k == 27:
                self.mode = "shelf"
                self.render(full=True)
            elif k in (10, 13):
                q = self.search_in.strip()
                self.mode = "shelf"
                if q:
                    self.status = f"Searching Gutenberg for '{q[:24]}'..."
                    self.render(full=True)
                    def _do_s():
                        hits = search_gutenberg_opds(q)
                        if hits:
                            self.shelf = hits
                            self.sel = 0
                            self.status = f"Found {len(hits)} books for '{q[:20]}' (Enter=Read, C=Classics)"
                        else:
                            self.status = f"No hits for '{q[:20]}' (press C for Classics)"
                        self.render(full=False)
                    threading.Thread(target=_do_s, daemon=True).start()
                else:
                    self.render(full=True)
            elif k in (8, 127):
                self.search_in = self.search_in[:-1]
                self.render(full=False)
            elif 32 <= k <= 126 and len(self.search_in) < 40:
                self.search_in += chr(k)
                self.render(full=False)
            return

        if self.mode == "goto":
            if k == 27:
                self.mode = "read"
                self.render(full=True)
            elif k in (10, 13):
                tot_pg = max(1, (len(self.book_lines) + self.LINES_PER_PAGE - 1) // self.LINES_PER_PAGE)
                if self.goto_in.isdigit():
                    pct = max(0, min(100, int(self.goto_in)))
                    self.page = int((pct * (tot_pg - 1)) / 100)
                    self.bookmarks[self.book_id] = self.page
                    self._save_bookmarks()
                self.mode = "read"
                self.render(full=True)
            elif k in (8, 127):
                self.goto_in = self.goto_in[:-1]
                self.render(full=False)
            elif ord("0") <= k <= ord("9") and len(self.goto_in) < 3:
                self.goto_in += chr(k)
                self.render(full=False)
            return

        if self.mode == "shelf":
            if k in (27, ord("q"), ord("Q")):
                self._quit()
            elif k in _usvc2._KEY_UP and self.sel > 0:
                self.sel -= 1
                self.render(full=False)
            elif k in _usvc2._KEY_DOWN and self.sel + 1 < len(self.shelf):
                self.sel += 1
                self.render(full=False)
            elif k in (10, 13) and self.shelf:
                bid, tit, _a = self.shelf[self.sel]
                self._open_book(bid, tit)
            elif k in (ord("s"), ord("S")):
                self.search_in = ""
                self.mode = "search"
                self.render(full=True)
            elif k in (ord("c"), ord("C")):
                self.shelf = list(_CLASSIC_BOOKS)
                self._scan_local_books()
                self.sel = 0
                self.status = "Restored Classic Bookshelf."
                self.render(full=False)
            return

        # Read mode
        tot_pg = max(1, (len(self.book_lines) + self.LINES_PER_PAGE - 1) // self.LINES_PER_PAGE)
        if k in (ord("q"), ord("Q")):
            self._save_bookmarks()
            self._quit()
        elif k in (27, ord("l"), ord("L")):
            self._save_bookmarks()
            self.mode = "shelf"
            self.render(full=True)
        elif k in (32, 13, ord("n"), ord("N")) or k in _usvc2._KEY_RIGHT or k in _usvc2._KEY_DOWN:
            if self.page + 1 < tot_pg:
                self.page += 1
                self.bookmarks[self.book_id] = self.page
                self._save_bookmarks()
                self.render(full=False)
        elif k in (8, ord("b"), ord("B"), ord("p"), ord("P")) or k in _usvc2._KEY_LEFT or k in _usvc2._KEY_UP:
            if self.page > 0:
                self.page -= 1
                self.bookmarks[self.book_id] = self.page
                self._save_bookmarks()
                self.render(full=False)
        elif k in (ord("g"), ord("G")):
            self.goto_in = ""
            self.mode = "goto"
            self.render(full=True)

    def on_click(self, r: int, c: int):
        if self.mode == "shelf" and 4 <= r <= 18:
            top = max(0, self.sel - 14)
            idx = top + (r - 4)
            if idx < len(self.shelf):
                self.sel = idx
                self.on_key(13)
        elif self.mode == "read":
            self.on_key(32 if c >= 40 else ord("b"))


# =========================================================================
# 2. Podcast & Custom RSS/Atom Reader ('podcast' + Stream 1 APU)
# =========================================================================
_DEFAULT_RSS_FEEDS: list[tuple[str, str]] = [
    ("Darknet Diaries [POD]", "https://feeds.megaphone.fm/darknetdiaries"),
    ("TWiT Tech Pod [POD]",   "https://feeds.twit.tv/twit.xml"),
    ("BBC Tech Life [POD]",   "https://podcasts.files.bbci.co.uk/p002w6r2.rss"),
    ("Hacker News [RSS]",     "https://hnrss.org/frontpage"),
    ("BBC Tech News [RSS]",   "https://feeds.bbci.co.uk/news/technology/rss.xml"),
]


def _is_safe_public_url(url: str) -> bool:
    """Block SSRF against loopback, link-local, RFC1918 private nets, and non-HTTP schemes."""
    try:
        u = urllib.parse.urlparse(url)
        if u.scheme not in ("http", "https") or not u.hostname:
            return False
        host = u.hostname.lower()
        if host in ("localhost", "localhost.localdomain") or host.endswith(".local"):
            return False
        infos = socket.getaddrinfo(host, u.port or (443 if u.scheme == "https" else 80), type=socket.SOCK_STREAM)
        for info in infos:
            ip = ipaddress.ip_address(info[4][0])
            if ip.is_private or ip.is_loopback or ip.is_link_local or ip.is_multicast or ip.is_reserved:
                return False
        return True
    except Exception:
        return False


def fetch_rss_or_atom(url: str, limit: int = 6) -> list[dict]:
    """Stream-parse first N RSS 2.0 or Atom items cleanly (handles multi-MB podcast feeds!)."""
    if not _is_safe_public_url(url):
        return []
    # Fetch up to 256 KB — plenty for the newest 6 items even on huge 10 MB podcast feeds!
    try:
        req = urllib.request.Request(url, headers={"User-Agent": "UNOS-Podcast/10.0"})
        with urllib.request.urlopen(req, timeout=6.0) as r:
            raw = r.read(262144)
    except Exception:
        return []
    if not raw:
        return []
    txt = raw.decode("utf-8", "ignore")
    out: list[dict] = []
    # Fast regex-based item extractor works even when feed is truncated after 256 KB!
    for m in re.finditer(r"<item\b[^>]*>(.*?)</item>", txt, re.S | re.I):
        blk = m.group(1)
        mt = re.search(r"<title[^>]*>(?:<!\[CDATA\[)?(.*?)(?:\]\]>)?</title>", blk, re.S | re.I)
        t = html.unescape(mt.group(1).strip()) if mt else "Untitled"
        t = " ".join(re.sub(r"<[^>]+>", " ", t).split()).translate(_SMART_TRANS)
        md = re.search(r"<(?:description|itunes:summary)[^>]*>(?:<!\[CDATA\[)?(.*?)(?:\]\]>)?</(?:description|itunes:summary)>", blk, re.S | re.I)
        d = html.unescape(md.group(1)) if md else t
        d = " ".join(re.sub(r"<[^>]+>", " ", d).split()).translate(_SMART_TRANS)
        ma = re.search(r'<enclosure\b[^>]*\burl=["\']([^"\']+)["\']', blk, re.I)
        aud = html.unescape(ma.group(1).strip()) if ma else ""
        out.append({"title": t, "desc": d or t, "audio": aud})
        if len(out) >= limit:
            return out
    if out:
        return out
    # Atom <entry> fallback
    for m in re.finditer(r"<entry\b[^>]*>(.*?)</entry>", txt, re.S | re.I):
        blk = m.group(1)
        mt = re.search(r"<title[^>]*>(?:<!\[CDATA\[)?(.*?)(?:\]\]>)?</title>", blk, re.S | re.I)
        t = " ".join(html.unescape(re.sub(r"<[^>]+>", " ", mt.group(1) if mt else "Untitled")).split()).translate(_SMART_TRANS)
        md = re.search(r"<(?:summary|content)[^>]*>(?:<!\[CDATA\[)?(.*?)(?:\]\]>)?</(?:summary|content)>", blk, re.S | re.I)
        d = " ".join(html.unescape(re.sub(r"<[^>]+>", " ", md.group(1) if md else t)).split()).translate(_SMART_TRANS)
        ma = re.search(r'<link\b[^>]*rel=["\']enclosure["\'][^>]*href=["\']([^"\']+)["\']', blk, re.I)
        aud = html.unescape(ma.group(1).strip()) if ma else ""
        out.append({"title": t, "desc": d or t, "audio": aud})
        if len(out) >= limit:
            break
    return out


class PodcastSession:
    """Handles Stream 4 'podcast' feeds, custom RSS subscriptions & Stream 1 APU podcast audio."""

    def __init__(self, send_raw_fn, get_user_fn, netfs, radio_src):
        self._send_raw = send_raw_fn
        self._get_user = get_user_fn
        self._netfs = netfs
        self._radio_src = radio_src
        self.feeds: list[tuple[str, str]] = list(_DEFAULT_RSS_FEEDS)
        self.cur_items: list[dict] = []
        self._load_saved()

    def _pref_path(self) -> pathlib.Path | None:
        u = self._get_user()
        if not u or self._netfs is None:
            return None
        try:
            return self._netfs.user_root(u) / ".unos_rss.json"
        except Exception:
            return None

    def _load_saved(self):
        p = self._pref_path()
        if p and p.is_file():
            try:
                d = json.loads(p.read_text(encoding="utf-8", errors="ignore"))
                if isinstance(d, list) and d:
                    self.feeds = [(str(x[0])[:24], str(x[1])) for x in d[:6] if isinstance(x, list) and len(x) == 2]
            except Exception:
                pass

    def _save_pref(self):
        p = self._pref_path()
        if p:
            try:
                p.write_text(json.dumps([[n, u] for n, u in self.feeds[:6]]), encoding="utf-8")
            except Exception:
                pass

    def _send_feeds(self):
        lines = [f"C{len(self.feeds)}"]
        for i, (nm, _u) in enumerate(self.feeds[:6]):
            lines.append(f"F{i}{nm[:24]}")
        self._send_raw(("\n".join(lines) + "\n").encode("ascii", "replace"))

    def handle_cmd(self, line: str):
        cmd = line.strip()
        if not cmd:
            return
        if cmd[0] == "L":
            self._load_saved()
            self._send_feeds()
        elif cmd[0] == "A" and len(cmd) > 2:
            raw_u = cmd[2:].strip()
            if not raw_u.startswith(("http://", "https://")):
                raw_u = "https://" + raw_u
            if not _is_safe_public_url(raw_u):
                self._send_raw(b"NBlocked/invalid URL\n")
                return
            host = urllib.parse.urlparse(raw_u).hostname or "Custom"
            lbl = host.replace("www.", "").replace("feeds.", "")[:18] + " [RSS]"
            if len(self.feeds) >= 6:
                self.feeds[-1] = (lbl, raw_u)
            else:
                self.feeds.append((lbl, raw_u))
            self._save_pref()
            self._send_feeds()
        elif cmd[0] == "X" and len(cmd) > 2:
            idx = int(cmd[2:].strip()) if cmd[2:].strip().isdigit() else -1
            if 0 <= idx < len(self.feeds) and len(self.feeds) > 1:
                self.feeds.pop(idx)
                self._save_pref()
            self._send_feeds()
        elif cmd[0] == "O" and len(cmd) > 2:
            idx = int(cmd[2:].strip()) if cmd[2:].strip().isdigit() else 0
            if 0 <= idx < len(self.feeds):
                _nm, url = self.feeds[idx]
                def _load():
                    its = fetch_rss_or_atom(url, 6)
                    self.cur_items = its
                    if not its:
                        self._send_raw(b"E0TFeed offline or empty\n")
                        return
                    lines = []
                    for i, it in enumerate(its[:6]):
                        tag = "A" if it["audio"] else "T"
                        pfx = "[>]" if it["audio"] else " - "
                        lines.append(f"E{i}{tag}{pfx}{it['title'][:21]}")
                    self._send_raw(("\n".join(lines) + "\n").encode("ascii", "replace"))
                threading.Thread(target=_load, daemon=True).start()
        elif cmd[0] == "R" and len(cmd) > 2:
            idx = int(cmd[2:].strip()) if cmd[2:].strip().isdigit() else 0
            if 0 <= idx < len(self.cur_items):
                it = self.cur_items[idx]
                lines = [f"T{it['title'][:25]}"]
                wrapped = _usvc2._wrap_text(it["desc"], 27)
                for i in range(6):
                    lines.append(f"B{i}{wrapped[i] if i < len(wrapped) else ''}")
                self._send_raw(("\n".join(lines) + "\n").encode("ascii", "replace"))
        elif cmd[0] == "P" and len(cmd) > 2:
            idx = int(cmd[2:].strip()) if cmd[2:].strip().isdigit() else 0
            if 0 <= idx < len(self.cur_items):
                it = self.cur_items[idx]
                aud = it.get("audio") or ""
                if aud and _is_safe_public_url(aud) and self._radio_src is not None:
                    self._radio_src.set_sdr_stream(aud, f"Pod: {it['title'][:15]}")
                    self._send_raw(f"NPod: {it['title'][:19]}\n".encode("ascii", "replace"))
                else:
                    self._send_raw(b"NNo audio enclosure\n")


# =========================================================================
# 3. Sandboxed Python 3 REPL & Script Studio ('tui:python')
# =========================================================================
_PY_EXAMPLES: list[tuple[str, str, str]] = [
    (
        "MANDEL.PY",
        "ASCII Mandelbrot Set Fractal Renderer",
        """chars = " .:-=+*#%@"
for y in range(-10, 11):
    row = ""
    for x in range(-28, 16):
        c = complex(x / 18.0, y / 9.5)
        z = 0j
        n = 0
        while abs(z) <= 2.0 and n < 18:
            z = z * z + c
            n += 1
        row += chars[min(9, n // 2)]
    print(row)
""",
    ),
    (
        "PRIMES.PY",
        "Sieve of Eratosthenes & Twin Primes up to 200",
        """n = 200
sieve = [True] * (n + 1)
for p in range(2, int(n ** 0.5) + 1):
    if sieve[p]:
        for m in range(p * p, n + 1, p):
            sieve[m] = False
primes = [i for i in range(2, n + 1) if sieve[i]]
twins = [(a, b) for a, b in zip(primes, primes[1:]) if b - a == 2]
print("Primes <= 200:", len(primes))
print(primes[:20])
print("Twin primes:", twins[:8])
""",
    ),
    (
        "PI_MC.PY",
        "Monte Carlo Estimation of Pi + Math Check",
        """import math, random
random.seed(42)
hits = sum(1 for _ in range(20000) if random.random()**2 + random.random()**2 <= 1.0)
est = 4.0 * hits / 20000
print(f"Estimated Pi : {est:.6f}")
print(f"math.pi      : {math.pi:.6f}")
print(f"Error        : {abs(est - math.pi):.6f}")
""",
    ),
    (
        "FIB.PY",
        "Fibonacci Sequence & Golden Ratio Convergence",
        """a, b = 0, 1
for i in range(1, 16):
    a, b = b, a + b
    ratio = b / a
    print(f"F({i:2d}) = {a:5d}   phi ~ {ratio:.8f}")
""",
    ),
]

_PY_SANDBOX_RUNNER = r'''
import ast, io, json, sys, contextlib

SAFE_MODULES = frozenset({
    "math", "cmath", "random", "statistics", "itertools", "functools",
    "collections", "string", "re", "json", "datetime", "time", "decimal",
    "fractions", "heapq", "bisect", "copy", "operator", "textwrap",
    "hashlib", "base64", "struct", "zlib", "binascii", "array", "calendar",
})

def safe_import(name, globals=None, locals=None, fromlist=(), level=0):
    root = name.split(".", 1)[0]
    if level != 0 or root not in SAFE_MODULES:
        raise ImportError(f"Sandbox: module '{name}' is not allowed")
    return __import__(name, globals, locals, fromlist, 0)

SAFE_BUILTINS = {
    "abs": abs, "all": all, "any": any, "ascii": ascii, "bin": bin, "bool": bool,
    "bytearray": bytearray, "bytes": bytes, "callable": callable, "chr": chr,
    "complex": complex, "dict": dict, "divmod": divmod, "enumerate": enumerate,
    "filter": filter, "float": float, "format": format, "frozenset": frozenset,
    "hash": hash, "hex": hex, "int": int, "isinstance": isinstance, "issubclass": issubclass,
    "iter": iter, "len": len, "list": list, "map": map, "max": max, "min": min,
    "next": next, "oct": oct, "ord": ord, "pow": pow, "print": print, "range": range,
    "repr": repr, "reversed": reversed, "round": round, "set": set, "slice": slice,
    "sorted": sorted, "str": str, "sum": sum, "tuple": tuple, "type": type, "zip": zip,
    "True": True, "False": False, "None": None,
    "Exception": Exception, "ValueError": ValueError, "TypeError": TypeError,
    "KeyError": KeyError, "IndexError": IndexError, "ZeroDivisionError": ZeroDivisionError,
    "RuntimeError": RuntimeError, "StopIteration": StopIteration, "AssertionError": AssertionError,
    "__import__": safe_import,
}

def check_ast(src):
    tree = ast.parse(src, mode="exec")
    for node in ast.walk(tree):
        if isinstance(node, ast.Attribute) and node.attr.startswith("_"):
            raise PermissionError(f"Sandbox: access to '{node.attr}' is blocked")
        if isinstance(node, ast.Name) and node.id.startswith("__"):
            raise PermissionError(f"Sandbox: name '{node.id}' is blocked")
        if isinstance(node, ast.Import):
            for a in node.names:
                if a.name.split(".", 1)[0] not in SAFE_MODULES:
                    raise PermissionError(f"Sandbox: import '{a.name}' blocked")
        if isinstance(node, ast.ImportFrom):
            mod = (node.module or "").split(".", 1)[0]
            if node.level != 0 or mod not in SAFE_MODULES:
                raise PermissionError(f"Sandbox: from '{node.module}' blocked")
    return tree

payload = json.loads(sys.stdin.read())
history = payload.get("history", [])
code = payload.get("code", "")
ns = {"__builtins__": SAFE_BUILTINS}
buf = io.StringIO()
try:
    for h in history:
        check_ast(h)
        exec(compile(h, "<repl>", "exec"), ns, ns)
    tree = check_ast(code)
    with contextlib.redirect_stdout(buf):
        if len(tree.body) == 1 and isinstance(tree.body[0], ast.Expr):
            val = eval(compile(ast.Expression(tree.body[0].value), "<repl>", "eval"), ns, ns)
            if val is not None:
                print(repr(val))
        else:
            exec(compile(tree, "<repl>", "exec"), ns, ns)
    out = buf.getvalue()
    print(json.dumps({"ok": True, "out": out[:3500]}))
except Exception as exc:
    out = buf.getvalue()
    print(json.dumps({"ok": False, "out": out[:2000], "err": f"{type(exc).__name__}: {exc}"}))
'''


def _set_py_limits():
    if resource is not None:
        try:
            resource.setrlimit(resource.RLIMIT_CPU, (3, 3))
            resource.setrlimit(resource.RLIMIT_AS, (96 * 1024 * 1024, 96 * 1024 * 1024))
            resource.setrlimit(resource.RLIMIT_FSIZE, (1024 * 1024, 1024 * 1024))
        except Exception:
            pass


def run_sandboxed_python(code: str, history: list[str] | None = None) -> tuple[bool, str]:
    """Execute Python code in an isolated python3 -I subprocess with strict AST & RLIMIT sandbox."""
    payload = json.dumps({"history": history or [], "code": code})
    try:
        res = subprocess.run(
            [sys.executable, "-I", "-c", _PY_SANDBOX_RUNNER],
            input=payload, capture_output=True, text=True, timeout=3.5,
            env={}, preexec_fn=_set_py_limits,
        )
        if res.returncode != 0:
            err = (res.stderr or res.stdout or "Sandbox killed (CPU/RAM limit)").strip()
            return False, err[:300]
        d = json.loads(res.stdout.strip().splitlines()[-1])
        out = d.get("out", "")
        if d.get("ok"):
            return True, out
        return False, (out + "\n" + d.get("err", "Error")).strip()
    except subprocess.TimeoutExpired:
        return False, "TimeoutError: execution exceeded 3.5s limit"
    except Exception as exc:
        return False, f"SandboxError: {exc}"


class PythonRepl80Session(_usvc2.Tui80Base):
    """80-Column Sandboxed Python 3 Interactive REPL & Multi-line Script Studio."""

    ED_ROWS = 15

    def __init__(self, send_raw_fn, get_user_fn, on_quit_fn, netfs=None):
        super().__init__(send_raw_fn, get_user_fn, on_quit_fn, bg=0x00, fg=0x3F)
        self._netfs = netfs
        self.mode = "repl"  # "repl" | "script" | "examples"
        self.history: list[str] = []       # accepted statements for REPL replay
        self.cmd_hist: list[str] = []      # Up/Down recall
        self.cmd_hpos = 0
        self.log: collections.deque[str] = collections.deque(maxlen=60)
        self.log.append("Python 3.x Sandboxed REPL (UNOS Build 10)")
        self.log.append("Safe stdlib: math, random, statistics, re, json, itertools, datetime...")
        self.log.append("Try: 2**64, [x*x for x in range(8)], or press [F1] Examples / [F4] Script!")
        self.prompt_in = ""
        # Script editor state
        self.fname = _PY_EXAMPLES[0][0]
        self.lines: list[str] = _PY_EXAMPLES[0][2].splitlines()
        self.cy = self.cx = self.top = 0
        self.ex_sel = 0
        self.out_lines: list[str] = ["Press [F5] to run script, [F2] Save H:/PY/, [F4] REPL."]

    def start(self):
        self.render(full=True)

    def _eval_repl(self, line: str):
        s = line.strip()
        self.log.append(f">>> {line}")
        if not s:
            self.render(full=False)
            return
        self.cmd_hist.append(line)
        self.cmd_hpos = len(self.cmd_hist)
        if s in ("clear", "cls"):
            self.log.clear()
            self.render(full=True)
            return
        if s == "reset":
            self.history.clear()
            self.log.append("(REPL state cleared)")
            self.render(full=False)
            return
        if s in ("quit", "exit", "exit()"):
            self._quit()
            return
        ok, out = run_sandboxed_python(line, self.history)
        if ok:
            # Persist assignments / defs / imports in REPL state (cap 40 statements)
            if any(k in s for k in ("=", "def ", "class ", "import ", "del ")):
                self.history.append(line)
                if len(self.history) > 40:
                    self.history.pop(0)
        if out:
            for ln in out.splitlines()[:16]:
                for wl in _usvc2._wrap_text(ln, 76) or [""]:
                    self.log.append(wl)
        self.render(full=False)

    def _run_script(self):
        code = "\n".join(self.lines) + "\n"
        ok, out = run_sandboxed_python(code, [])
        res_lines = [ln[:78] for ln in out.splitlines()] if out else (["(No output)"] if ok else ["Error"])
        self.out_lines = res_lines[:5] if ok else ["ERROR:"] + res_lines[:4]
        self.render(full=False)

    def _save_script(self):
        u = self._user()
        if not u or self._netfs is None:
            self.out_lines = ["Guest mode: sign in to save .PY to H:/PY/ (F5 Run still works!)"]
            return
        d = self._netfs.user_root(u) / "PY"
        d.mkdir(parents=True, exist_ok=True)
        fn = re.sub(r"[^A-Za-z0-9_.\-]", "", self.fname.upper())[:12] or "SCRIPT.PY"
        if not fn.endswith(".PY"):
            fn = fn[:9] + ".PY"
        (d / fn).write_text("\n".join(self.lines) + "\n", encoding="utf-8")
        self.out_lines = [f"Saved H:/PY/{fn} ({len(self.lines)} lines)"]

    def render(self, full: bool = False):
        rows = [""] * 23
        if self.mode == "examples":
            rows[0] = " PYTHON 3 EXAMPLES -- PICK A SCRIPT TO LOAD & RUN                             "
            rows[1] = "=" * 80
            for i, (fn, desc, _src) in enumerate(_PY_EXAMPLES):
                mark = ">>" if i == self.ex_sel else "  "
                rows[4 + i * 2] = f"  {mark} [{i + 1}] {fn:<12} -- {desc[:56]}"
            rows[21] = "-" * 80
            rows[22] = " [Up/Dn] Select   [Enter] Load into Script Editor   [Esc] Back"
            self._emit_screen(rows, full=full)
            return

        if self.mode == "script":
            self.cy = max(0, min(len(self.lines) - 1, self.cy))
            self.cx = max(0, min(len(self.lines[self.cy]), self.cx))
            if self.cy < self.top:
                self.top = self.cy
            elif self.cy >= self.top + self.ED_ROWS:
                self.top = self.cy - self.ED_ROWS + 1
            rows[0] = f" PYTHON SCRIPT | {self.fname:<12} | Ln {self.cy + 1:2d} Col {self.cx + 1:2d} | [F5]Run [F4]REPL [F6]Quit "
            for i in range(self.ED_ROWS):
                li = self.top + i
                rows[1 + i] = (f"{li + 1:3d}|" + self.lines[li][:75]) if li < len(self.lines) else "  ~|"
            rows[16] = "-" * 80
            for i in range(5):
                rows[17 + i] = " " + (self.out_lines[i][:78] if i < len(self.out_lines) else "")
            rows[22] = " [F1]Examples  [F2]Save H:/PY  [F4]REPL Mode  [F5]Run Script  [F6]Quit"
            self._emit_screen(rows, full=full, cur=(1 + (self.cy - self.top), min(79, 4 + self.cx)))
            return

        rows[0] = f" PYTHON 3 SANDBOX REPL | User:{self._uname():<11} | [F1]Ex [F4]Script [F6]Quit "
        rows[1] = "=" * 80
        vis = list(self.log)[-18:]
        for i, ln in enumerate(vis):
            rows[2 + i] = " " + ln[:78]
        rows[20] = "-" * 80
        rows[21] = f" >>> {self.prompt_in}_"
        rows[22] = " Enter: Eval | Up/Dn: History | [F1]Examples [F4]Script Mode [F6]Quit"
        self._emit_screen(rows, full=full, cur=(21, min(79, 5 + len(self.prompt_in))))

    def on_key(self, k: int):
        if self.mode == "examples":
            if k == 27:
                self.mode = "repl"
                self.render(full=True)
            elif k in _usvc2._KEY_UP and self.ex_sel > 0:
                self.ex_sel -= 1
                self.render(full=False)
            elif k in _usvc2._KEY_DOWN and self.ex_sel + 1 < len(_PY_EXAMPLES):
                self.ex_sel += 1
                self.render(full=False)
            elif k in (10, 13) or (ord("1") <= k <= ord("4")):
                idx = (k - ord("1")) if (ord("1") <= k <= ord("4")) else self.ex_sel
                fn, desc, src = _PY_EXAMPLES[idx % len(_PY_EXAMPLES)]
                self.fname = fn
                self.lines = src.splitlines()
                self.cy = self.cx = self.top = 0
                self.mode = "script"
                self.out_lines = [f"Loaded {fn}: {desc} — press [F5] to run!"]
                self.render(full=True)
            return

        if k == 0x13:  # F6 -> Quit
            self._quit()
            return
        if k == 0x0E:  # F1 -> Examples
            self.mode = "examples"
            self.render(full=True)
            return
        if k == 0x11:  # F4 -> Toggle REPL / Script
            self.mode = "script" if self.mode == "repl" else "repl"
            self.render(full=True)
            return

        if self.mode == "script":
            if k == 0x0F:  # F2 Save
                self._save_script()
                self.render(full=False)
                return
            if k == 0x12:  # F5 Run
                self._run_script()
                return
            ln = self.lines[self.cy]
            if k in _usvc2._KEY_UP:
                self.cy = max(0, self.cy - 1)
            elif k in _usvc2._KEY_DOWN:
                self.cy = min(len(self.lines) - 1, self.cy + 1)
            elif k in _usvc2._KEY_LEFT and self.cx > 0:
                self.cx -= 1
            elif k in _usvc2._KEY_RIGHT and self.cx < len(ln):
                self.cx += 1
            elif k in (8, 127):
                if self.cx > 0:
                    self.lines[self.cy] = ln[:self.cx - 1] + ln[self.cx:]
                    self.cx -= 1
                elif self.cy > 0:
                    prev = self.lines[self.cy - 1]
                    self.cx = len(prev)
                    self.lines[self.cy - 1] = prev + self.lines.pop(self.cy)
                    self.cy -= 1
            elif k == 13:
                ind = len(ln) - len(ln.lstrip(" "))
                self.lines[self.cy] = ln[:self.cx]
                self.lines.insert(self.cy + 1, (" " * ind) + ln[self.cx:])
                self.cy += 1
                self.cx = ind
            elif k == 9:
                self.lines[self.cy] = ln[:self.cx] + "    " + ln[self.cx:]
                self.cx += 4
            elif 32 <= k <= 126 and len(ln) < 74:
                self.lines[self.cy] = ln[:self.cx] + chr(k) + ln[self.cx:]
                self.cx += 1
            self.render(full=False)
            return

        # REPL mode
        if k == 27:
            self._quit()
        elif k in (10, 13):
            c = self.prompt_in
            self.prompt_in = ""
            self._eval_repl(c)
        elif k in _usvc2._KEY_UP and self.cmd_hist:
            self.cmd_hpos = max(0, self.cmd_hpos - 1)
            self.prompt_in = self.cmd_hist[self.cmd_hpos]
            self.render(full=False)
        elif k in _usvc2._KEY_DOWN and self.cmd_hist:
            self.cmd_hpos = min(len(self.cmd_hist), self.cmd_hpos + 1)
            self.prompt_in = self.cmd_hist[self.cmd_hpos] if self.cmd_hpos < len(self.cmd_hist) else ""
            self.render(full=False)
        elif k in (8, 127):
            self.prompt_in = self.prompt_in[:-1]
            self.render(full=False)
        elif 32 <= k <= 126 and len(self.prompt_in) < 70:
            self.prompt_in += chr(k)
            self.render(full=False)

    def on_click(self, r: int, c: int):
        if self.mode == "examples" and r in (4, 6, 8, 10):
            self.ex_sel = (r - 4) // 2
            self.on_key(13)
        elif self.mode == "script" and r == 22:
            if c < 15: self.on_key(0x0E)
            elif c < 31: self.on_key(0x0F)
            elif c < 46: self.on_key(0x11)
            elif c < 63: self.on_key(0x12)
            else: self.on_key(0x13)
