#!/usr/bin/env python3
"""Shared source definitions and PCM helpers for MegaBomber's 4-bit ADPCM build."""
from pathlib import Path
import subprocess, tempfile

RATE = 15180
SAMPLES_PER_FRAME = 253
SECTOR = 512
SILENCE_THRESHOLD = 2
ONESHOT_TAIL_SAMPLES = RATE // 50
AUX_TAIL_SAMPLES = 16
MAX_SEG_SAMPLES = 30 * RATE

def scaled8(v):
    return int(round((v * RATE / 15720.0) / 8.0)) * 8

SETUP_LOOP_START = scaled8(44)
SETUP_LOOP_END = scaled8(565324)
BOMB_LOOP_START = scaled8(190076)
BOMB_LOOP_END = scaled8(1331264)
EXTREME_LOOP_START = 0
EXTREME_LOOP_END = scaled8(981256)

SOURCES = {
    'title': 'title.flac', 'setup': 'prebattle.flac', 'pregame': 'ready.flac',
    'bomb': 'battle0.flac', 'bomb_critical': 'battle0-critical.flac',
    'extreme': 'battle1.flac', 'extreme_critical': 'battle1-critical.flac',
    'draw': 'draw.flac', 'trophy': 'trophy.flac', 'winner': 'winner.flac', 'pause': 'pause.flac',
}
SFX_SOURCES = [
    ('BELL','bell.wav'), ('PICKUP','pickup.wav'),
    ('EXPLODE1','explode1.wav'), ('EXPLODE2','explode2.wav'), ('EXPLODE3','explode3.wav'),
    ('BOUNCE','bounce.wav'), ('KICK','kick.wav'), ('PLANT','plant.wav'),
    ('PAUSE','pause.wav'), ('SELECT','select.wav'), ('BACK','back.wav'),
    ('CURSOR','cursor.wav'), ('TELEPORT','teleport.wav'), ('CARTMOVE','cartmove.wav'),
    ('CARTSTOP','cartstop.wav'), ('JUMP','jump.wav'), ('APPLAUSE','applause.wav'),
]
VOICE_SOURCES = [
    ('STUCK','stuckvoice.wav'), ('HURRYUP','hurryupvoice.wav'),
    ('DRAWGAME','drawgamevoice.wav'), ('DEATH','deathvoice.wav'), ('THROW','throwvoice.wav'),
]

def decode_pcm(path: Path) -> bytes:
    with tempfile.NamedTemporaryFile(suffix='.raw') as t:
        subprocess.check_call(['ffmpeg','-v','error','-y','-i',str(path),'-ac','1','-ar',str(RATE),'-f','u8',t.name])
        return Path(t.name).read_bytes()

def trim_edges(raw: bytes, keep_tail=True, tail_samples=ONESHOT_TAIL_SAMPLES) -> bytes:
    lo, hi = 0, len(raw)
    while lo < hi and abs(raw[lo]-128) <= SILENCE_THRESHOLD: lo += 1
    while hi > lo and abs(raw[hi-1]-128) <= SILENCE_THRESHOLD: hi -= 1
    if keep_tail: hi = min(len(raw), hi + tail_samples)
    return raw[lo:hi]

def align8(raw: bytes, pad=True) -> bytes:
    n = len(raw) & ~7
    if len(raw) == n: return raw
    if not pad: return raw[:n]
    return raw + bytes([128]) * (8-(len(raw)&7))

def find_boundary(raw: bytes, nominal: int, lo: int, hi: int) -> int:
    radius = RATE // 4
    a = max(lo+8, nominal-radius)
    b = min(hi-8, nominal+radius)
    a = (a+7)&~7; b &= ~7
    best = None
    for i in range(a,b+1,8):
        score = abs(raw[i]-128)*5 + abs(raw[i-1]-128)*3 + abs(raw[i]-raw[i-1])*2
        if best is None or score < best[0]: best=(score,i)
    return best[1] if best else (nominal & ~7)
