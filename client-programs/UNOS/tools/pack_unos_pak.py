#!/usr/bin/env python3
"""Append UNOS Asset Pack (UNAS), embedded UNPK VM-app pack, AND fixed-size SD save/UNOSFS
region inside UNOS.UZE.

Layout of UNOS.UZE (512-byte sectors):
  Sectors   0..120 (bytes      0.. 61,951): 512B .UZE header + <=61,440B AVR ROM (zero-padded)
  Sector       121 (bytes 61,952.. 62,463): UNPK directory sector (512 B):
      [0..3]     "UNPK"
      [4]        count (1..31)
      [5]        reserved (0)
      [6..7]     uint16_t save_start_sec  (320 -> offset 163,840 B)
      [8..9]     uint16_t save_total_secs (544 -> 16 KiB state + 256 KiB U:/ UNOSFS)
      [10..11]   uint16_t asset_start_sec (122)
      [12..13]   uint16_t asset_bytes     (1322)
      [14..15]   reserved (0)
      [16 + i*16]: 16-byte entry:
          char     name[10]    (uppercase ASCII, NUL-padded)
          uint16_t start_sec   (relative sector offset after sector 121)
          uint16_t byte_len    (exact .UAP size in bytes, <= 7168)
          uint8_t  kind        (.UAP kind: 1=VM, 2=Z80, 3=VM GUI, 4=VM 80-Col)
          uint8_t  flags       (0)
  Sectors 122..124 (bytes 62,464.. 63,999): UNAS Asset Pack (font5x7, icons16, 24 themes, synth songs)
  Sectors 125..319 (bytes 64,000..163,839): 512B-aligned .UAP binaries (97.5 KiB budget)
  Sectors 320..351 (bytes 163,840..180,223): Fixed 16 KiB UNOS State (Prefs/Docs/Paint/Wall)
  Sectors 352..863 (bytes 180,224..442,367): Fixed 256 KiB U:/ UNOSFS container (64 x 4 KiB)
"""
import argparse
import pathlib
import re
import struct

UNPK_START_SEC = 121
UNPK_DIR_SECS = 4                   # Sectors 121..124: header + up to 127 embedded apps
UNPK_OFFSET = UNPK_START_SEC * 512  # 61,952 bytes
ASSET_START_SEC = 125               # Sectors 125..130: 3,072 B UNAS (font+icons+themes+songs+64 Start items)
ASSET_SECS = 6                      # 3,072 B
SAVE_START_SEC = 1024               # 524,288 bytes (leaves 893 sectors = 446.5 KiB for up to 127 UNPK apps)
SAVE_STATE_SECS = 32                # 16 KiB: Prefs (4K), Docs (4K), Paint (4K), Wallpaper (4K)
SAVE_UNFS_SECS = 512                # 256 KiB: U:/ UNOSFS container (64 x 4 KiB blocks)
SAVE_TOTAL_SECS = SAVE_STATE_SECS + SAVE_UNFS_SECS  # 544 sectors = 272 KiB

ICONS16 = [
    bytes([0x00,0x00, 0x3E,0x00, 0x41,0x00, 0x7F,0xFC, 0x40,0x02, 0x40,0x02, 0x5F,0xFA, 0x40,0x02,
           0x40,0x02, 0x40,0x02, 0x40,0x02, 0x40,0x02, 0x7F,0xFE, 0x00,0x00, 0x00,0x00, 0x00,0x00]),
    bytes([0x00,0x00, 0x3F,0xE0, 0x20,0x30, 0x20,0x28, 0x2F,0xFC, 0x20,0x04, 0x2F,0xE4, 0x20,0x04,
           0x2F,0xC4, 0x20,0x04, 0x2F,0x84, 0x20,0x04, 0x20,0x04, 0x3F,0xFC, 0x00,0x00, 0x00,0x00]),
    bytes([0x00,0x00, 0x0F,0xE0, 0x30,0x18, 0x46,0x64, 0x46,0x64, 0x80,0x02, 0x8C,0x32, 0x8C,0x02,
           0x80,0x06, 0x40,0x1C, 0x43,0xE0, 0x3C,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00]),
    bytes([0x01,0x80, 0x01,0x80, 0x21,0x84, 0x17,0xE8, 0x0F,0xF0, 0x1F,0xF8, 0x7E,0x7E, 0x7E,0x7E,
           0x1F,0xF8, 0x0F,0xF0, 0x17,0xE8, 0x21,0x84, 0x01,0x80, 0x01,0x80, 0x00,0x00, 0x00,0x00]),
    bytes([0x1F,0xF8, 0x20,0x04, 0x2F,0xF4, 0x28,0x14, 0x2F,0xF4, 0x20,0x04, 0x2D,0xB4, 0x2D,0xB4,
           0x20,0x04, 0x2D,0xB4, 0x2D,0xB4, 0x20,0x04, 0x2D,0xB4, 0x20,0x04, 0x1F,0xF8, 0x00,0x00]),
    bytes([0x00,0x00, 0x3F,0xFC, 0x40,0x02, 0x5F,0xFA, 0x50,0x0A, 0x54,0x2A, 0x54,0x2A, 0x54,0x2A,
           0x53,0xCA, 0x5F,0xFA, 0x40,0x02, 0x7F,0xFE, 0x2A,0xAC, 0x2A,0xAC, 0x3F,0xFC, 0x00,0x00]),
]

# 24 Curated 4+4 Split-Palette Themes (BBGGGRRR): name[9], ws[4], tb[4]
THEMES = [
    # Page 1 (0..11)
    ("Workbnch", (0x00, 0xFF, 0xAD, 0xD1), (0x00, 0xFF, 0x40, 0x2F)),  # 0: Amiga Workbench 2 (Default)
    ("SymbOS",   (0x00, 0xFF, 0xB6, 0x98), (0x00, 0xFF, 0xC8, 0x3F)),  # 1: EP128 SymbOS
    ("SymbAmbr", (0x00, 0x7F, 0x2F, 0x15), (0x00, 0x7F, 0x14, 0x37)),  # 2: SymbOS Amber
    ("AmberCRT", (0x00, 0x37, 0x1E, 0x0B), (0x00, 0x3F, 0x0B, 0x27)),  # 3: Phosphor Amber CRT
    ("GreenCRT", (0x00, 0x3B, 0x18, 0x08), (0x00, 0x3E, 0x08, 0x32)),  # 4: P31 Green CRT
    ("Win95",    (0x00, 0xFF, 0xAD, 0x90), (0x00, 0xFF, 0xAD, 0xC0)),  # 5: Windows 95
    ("MacOS 7",  (0x00, 0xFF, 0xDB, 0x92), (0x00, 0xFF, 0x92, 0xDB)),  # 6: Mac System 7 Platinum
    ("C64 GEOS", (0x00, 0xFF, 0xDB, 0xC9), (0x00, 0xFF, 0x80, 0xF3)),  # 7: Commodore 64 GEOS
    ("NeXTSTEP", (0x00, 0xFF, 0x92, 0x49), (0x00, 0xFF, 0x49, 0xB6)),  # 8: NeXTSTEP Slate
    ("SolarWrm", (0x00, 0xBF, 0xB6, 0x52), (0x00, 0xBF, 0x49, 0x2F)),  # 9: Solar Warm
    ("Forest",   (0x00, 0xFF, 0xBA, 0x18), (0x00, 0xFF, 0x10, 0x3E)),  # 10: Forest Mint
    ("Cyber",    (0x00, 0xF8, 0x89, 0x40), (0x00, 0xFF, 0x04, 0x3F)),  # 11: Cyber Night
    # Page 2 (12..23)
    ("AtariTOS", (0x00, 0xFF, 0xDB, 0x18), (0x00, 0xFF, 0x10, 0x3E)),  # 12: Atari ST GEM/TOS
    ("Amiga1.3", (0x00, 0xFF, 0x2F, 0xC0), (0x00, 0xFF, 0xC0, 0x2F)),  # 13: Amiga Workbench 1.3
    ("DOS Edit", (0x00, 0xFF, 0xB6, 0x80), (0x00, 0xFF, 0x80, 0xF8)),  # 14: MS-DOS Edit Blue
    ("BeOS",     (0x00, 0xFF, 0xDB, 0x90), (0x00, 0xFF, 0xAD, 0x3F)),  # 15: BeOS Yellow/Gray
    ("OS/2",     (0x00, 0xFF, 0xB6, 0x89), (0x00, 0xFF, 0x80, 0x36)),  # 16: OS/2 Warp
    ("Solaris",  (0x00, 0xFF, 0xE6, 0xA4), (0x00, 0xFF, 0x84, 0x3F)),  # 17: Sun CDE / Solaris
    ("Dracula",  (0x00, 0xFF, 0x8A, 0x49), (0x00, 0xFF, 0x48, 0xE7)),  # 18: Dracula Purple
    ("Gruvbox",  (0x00, 0xBF, 0x6D, 0x14), (0x00, 0xBF, 0x0C, 0x37)),  # 19: Gruvbox Warm
    ("Nord",     (0x00, 0xFF, 0xDA, 0x88), (0x00, 0xFF, 0x48, 0xF0)),  # 20: Nord Arctic
    ("GameBoy",  (0x00, 0x3F, 0x2A, 0x10), (0x00, 0x3F, 0x10, 0x36)),  # 21: DMG Game Boy Olive
    ("Synthwav", (0x00, 0xF8, 0x85, 0x44), (0x00, 0xFF, 0x44, 0xE7)),  # 22: Synthwave Magenta
    ("MonoInk",  (0x00, 0xFF, 0xDB, 0x6D), (0x00, 0xFF, 0x49, 0xFF)),  # 23: E-Ink Monochrome
]

NOTE_INC = [
       0,  545,  612,  687,  728,  817,  917, 1029, 1090,
    1224, 1373, 1455, 1633, 1833, 2058, 2180, 2447, 2746
]
MUSIC_LEAD = [
    [15, 0,12,10, 13, 0,12, 0, 11,12,13,15, 16, 0,12, 0],
    [13,15,17, 0, 16,15,13,12, 13, 0,10,12, 13,15,12, 0],
    [ 9,11,13,16, 15,13,11, 9, 10,12,14,17, 16,14,12, 0],
]
MUSIC_ARP = [
    [ 8,10,12,10,  6, 8,10, 8,  4, 6, 8, 6,  5, 7, 9, 7],
    [ 6, 8,10,13,  5, 7, 9,12,  4, 6, 8,11,  5, 7,10,12],
    [ 2, 4, 6, 9,  2, 4, 6, 9,  3, 5, 7,10,  5, 7, 9,12],
]
MUSIC_BASS = [
    [ 1, 1, 8, 1,  6, 6, 6, 5,  4, 4, 4, 4,  5, 5, 2, 5],
    [ 6, 0, 6, 8,  5, 0, 5, 7,  4, 0, 4, 6,  3, 5, 6, 5],
    [ 2, 2, 9, 2,  4, 4, 4, 2,  3, 3,10, 3,  5, 5, 7, 5],
]
MUSIC_NAMES = ["1: SymbOS Breeze", "2: UzeNet Groove", "3: Cyber Pulse"]

# Start Menu Submenus stored in UNAS SPI RAM (0 bytes ATmega644 PROGMEM!)
# Action codes: \x01..\x05 = native windows (APP_*+1), \x06 = 80-col, \x07 = FW check, else UNPK name
START_SUBMENUS = [
    # 0: Programs (16)
    [
        ("Files", "FILES"), ("Find Files", "FIND"), ("Text Edit", "EDIT"),
        ("UNOS Paint", "PAINT"), ("Sprite Lab", "SPRITE"), ("Tracker", "TRACKER"),
        ("Docs/PDF", "DOCS"), ("Notes", "NOTES"), ("UzeCalc", "SHEET"),
        ("Cmd Shell", "\x03"), ("80-Col", "\x06"), ("AI Agent", "AGENT"),
        ("Uzebox IDE", "UZEIDE"), ("Python 3", "PYTHON"), ("Retro VM", "RETROVM"),
        ("YouTube", "YOUTUBE"),
    ],
    # 1: Internet (16)
    [
        ("Network", "NETMENU"), ("Radio/Mus", "\x04"), ("Uze Phone", "PHONE"),
        ("Weather", "WEATHER"), ("Stocks/BTC", "TICKER"), ("Podcast/RSS", "PODCAST"),
        ("Teletext", "TELETEXT"), ("UzeMail", "UZEMAIL"), ("BBS Dialer", "BBS"),
        ("Uze Live", "LIVE"), ("Uze Chat", "CHAT"), ("IRC Chat", "IRC"),
        ("Retro Web", "WEB"), ("TUI Portal", "PORTAL"), ("Whiteboard", "WBOARD"),
        ("Lichess", "LICHESS"),
    ],
    # 2: Games (16) — Fuji Lobby also launches Fujitzee, Fujirkle, Barrage, Battleship & 5 Card Stud
    [
        ("Game Lib", "GAMES"), ("ROM Store", "STORE"), ("Arcade Pack", "ARCADE"),
        ("Puzzle Pack", "PUZZLE"), ("Ent. Pack", "WEPACK"), ("Fuji Lobby", "FNLOBBY"),
        ("Battleship", "BSHIP"), ("Hold'em", "HOLDEM"), ("5 Card Stud", "5CARD"),
        ("Backgammon", "BGAMMON"), ("C. Checkers", "CCHECK"), ("Z-Fiction", "ZFICTION"),
        ("Solitaire", "SOLITAIR"), ("Mines", "MINES"), ("Snake", "SNAKE"),
        ("Sokoban", "SOKOBAN"),
    ],
    # 3: System (16)
    [
        ("Control", "\x02"), ("Settings", "SETTINGS"), ("Profile/Lk", "PROFILE"),
        ("App Mgr", "APPMGR"), ("Print PDF", "PRINT"), ("Home Auto", "HOME"),
        ("VNC/Assist", "VNC"), ("Sound Lab", "SOUND"), ("Net & HW", "NETDIAG"),
        ("Quick Run", "LAUNCH"), ("Clock/Cal", "CLOCK"), ("Calculator", "CALC"),
        ("Zip/Unzip", "ZIP"), ("Screen Svr", "SAVER"), ("Sys Mon", "MON"),
        ("Disk Util", "DISKUTIL"),
    ],
]
MENU_MAX_ITEMS = 64  # 64 x 12 B labels (768 B) + 64 x 10 B acts (640 B) + 4 B counts = 1412 B


def build_asset_pack(unos_root: pathlib.Path) -> bytes:
    font_text = (unos_root / "gfx" / "font5x7.inc").read_text()
    hex_vals = [int(x, 16) for x in re.findall(r"0x([0-9a-fA-F]{2})", font_text)]
    if len(hex_vals) != 95 * 5:
        raise RuntimeError(f"Expected 475 font bytes in font5x7.inc, got {len(hex_vals)}")
    out = bytearray(16)
    out[0:4] = b"UNAS"
    out[4] = len(THEMES)
    out[5] = len(ICONS16)
    out += bytes(hex_vals)                  # +16..490  (475 B)
    for ic in ICONS16:
        out += ic                           # +491..682 (192 B)
    for name, ws, tb in THEMES:
        nm = name[:8].encode("ascii").ljust(9, b"\x00")
        out += nm + bytes(ws) + bytes(tb)   # +683..1090 (24 * 17 = 408 B)
    for v in NOTE_INC:
        out += struct.pack("<H", v)         # +1091..1126 (36 B)
    for trk in MUSIC_LEAD:
        out += bytes(trk)                   # +1127..1174 (48 B)
    for trk in MUSIC_ARP:
        out += bytes(trk)                   # +1175..1222 (48 B)
    for trk in MUSIC_BASS:
        out += bytes(trk)                   # +1223..1270 (48 B)
    for nm in MUSIC_NAMES:
        out += nm[:16].encode("ascii").ljust(17, b"\x00")  # +1271..1321 (51 B)
    assert len(out) == 1322, f"Unexpected UNAS pre-menu len: {len(out)}"
    # +1322..1325: sub_cnt[4]
    out += bytes([len(cat) for cat in START_SUBMENUS])
    flat = [it for cat in START_SUBMENUS for it in cat]
    assert len(flat) <= MENU_MAX_ITEMS, f"Too many Start menu items ({len(flat)} > {MENU_MAX_ITEMS})"
    # +1326..2093: 64 x 12 B labels (NUL-terminated)
    for i in range(MENU_MAX_ITEMS):
        lbl = flat[i][0][:11].encode("ascii", "ignore") if i < len(flat) else b""
        out += lbl.ljust(12, b"\x00")
    # +2094..2733: 64 x 10 B action codes/names (NUL-terminated)
    for i in range(MENU_MAX_ITEMS):
        act = flat[i][1][:9].encode("latin1") if i < len(flat) else b""
        out += act.ljust(10, b"\x00")
    assert len(out) == 2734, f"Unexpected UNAS len: {len(out)}"
    return bytes(out)


def pack_unos_uze(uze_path: pathlib.Path, apps: list[tuple[str, pathlib.Path]]) -> dict:
    unos_root = pathlib.Path(__file__).resolve().parents[1]
    raw = uze_path.read_bytes()
    if len(raw) < 512 or raw[:6] != b"UZEBOX":
        raise RuntimeError(f"{uze_path} is not a valid .UZE ROM")
    prog_size = struct.unpack_from("<I", raw, 8)[0]
    if prog_size > 61440:
        raise RuntimeError(f"AVR program exceeds 60K ({prog_size} > 61440)")
    base = raw[:512 + prog_size]
    if len(base) > UNPK_OFFSET:
        raise RuntimeError(f"Base ROM exceeds UNPK offset ({len(base)} > {UNPK_OFFSET})")
    base += b"\x00" * (UNPK_OFFSET - len(base))

    if len(apps) > 127:
        raise RuntimeError("UNPK supports at most 127 embedded apps")

    assets_raw = build_asset_pack(unos_root)
    assets_padded = assets_raw + b"\x00" * (ASSET_SECS * 512 - len(assets_raw))

    dir_secs = bytearray(UNPK_DIR_SECS * 512)
    dir_secs[0:4] = b"UNPK"
    dir_secs[4] = len(apps)
    dir_secs[5] = UNPK_DIR_SECS
    struct.pack_into("<HHHH", dir_secs, 6, SAVE_START_SEC, SAVE_TOTAL_SECS, ASSET_START_SEC, len(assets_raw))

    payload = bytearray(assets_padded)
    cur_sec = UNPK_DIR_SECS + ASSET_SECS  # relative to sector 121 (apps start at sector 128)
    seen_paths: dict[pathlib.Path, tuple[int, int, int, int]] = {}
    manifest = []
    for i, (name, path) in enumerate(apps):
        rpath = path.resolve()
        if rpath in seen_paths:
            sec0, blen, kind, nsec = seen_paths[rpath]
        else:
            blob = path.read_bytes()
            if len(blob) < 22 or blob[:4] != b"UAPP":
                raise RuntimeError(f"{path} is not a valid .UAP binary")
            if len(blob) > 10240:
                raise RuntimeError(f"{path} exceeds 10240 B staging cap ({len(blob)} B)")
            kind = blob[4]
            blen = len(blob)
            sec0 = cur_sec
            nsec = (blen + 511) // 512
            payload += blob + b"\x00" * (nsec * 512 - blen)
            cur_sec += nsec
            seen_paths[rpath] = (sec0, blen, kind, nsec)
        nm = name.upper()[:10].encode("ascii", "ignore").ljust(10, b"\x00")
        struct.pack_into("<10sHHBB", dir_secs, 16 + i * 16, nm, sec0, blen, kind, 0)
        manifest.append((name.upper()[:10], kind, blen, sec0, nsec))

    apps_end_sec = UNPK_START_SEC + cur_sec
    if apps_end_sec > SAVE_START_SEC:
        raise RuntimeError(f"UNPK apps exceed SAVE_START_SEC ({apps_end_sec} > {SAVE_START_SEC})")

    pad_to_save = b"\x00" * ((SAVE_START_SEC - apps_end_sec) * 512)
    save_region = b"\x00" * (SAVE_TOTAL_SECS * 512)

    final = base + bytes(dir_secs) + bytes(payload) + pad_to_save + save_region
    uze_path.write_bytes(final)
    return {
        "prog_size": prog_size,
        "total_uze_bytes": len(final),
        "embedded_count": len(manifest),
        "asset_bytes": len(assets_raw),
        "themes": len(THEMES),
        "save_kb": (SAVE_TOTAL_SECS * 512) // 1024,
        "apps": manifest,
    }


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("uze", type=pathlib.Path)
    ap.add_argument("entries", nargs="+", help="NAME=PATH.UAP pairs")
    args = ap.parse_args()
    apps = []
    for item in args.entries:
        if "=" in item:
            nm, p = item.split("=", 1)
            apps.append((nm, pathlib.Path(p)))
        else:
            p = pathlib.Path(item)
            apps.append((p.stem, p))
    info = pack_unos_uze(args.uze, apps)
    print(f"Packed {args.uze}: prog={info['prog_size']}B total={info['total_uze_bytes']}B "
          f"(+{info['asset_bytes']}B UNAS [{info['themes']} themes], +{info['save_kb']}KB SD save, "
          f"{info['embedded_count']} embedded UNPK apps: "
          + ", ".join(f"{n}({b}B)" for n, _k, b, _s, _ns in info["apps"]) + ")")


if __name__ == "__main__":
    main()
