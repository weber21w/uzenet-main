#!/usr/bin/env python3
"""Build MegaBomber EX's direct-scanline 2-bit ADPCM assets.

MegaBomber's EX mixer produces one sample on each of the 253 normal NTSC
scanlines.  The 18 double-rate vertical-sync half-lines remain timing-only,
so the exact playback rate is 253*60 = 15,180 Hz.

The Tower scanline mixer owns a 16-bit count of two-byte refill pairs.  Long
music is therefore encoded as independently-reset segments no longer than
30 seconds.  Runtime pre-arms the following segment through Tower's existing
loop-prefetch machinery; no decoded PCM frame buffer is used.
"""
from pathlib import Path
import argparse, subprocess, tempfile, struct, sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
from adpcm_codec import encode_precedent, decode_precedent

RATE = 15180
SAMPLES_PER_FRAME = 253
SECTOR = 512
HEADER = SECTOR
CRITICAL_SAMPLES = 60 * RATE
MAX_SEG_SAMPLES = 30 * RATE              # safely below Tower's 65535-pair cap
MAX_PACKED_BYTES = 131070
SILENCE_THRESHOLD = 2
ONESHOT_TAIL_SAMPLES = RATE // 50
AUX_TAIL_SAMPLES = 16  # 1.05 ms; shortest common tail that keeps every live aux clip centered

# Recovered at 15,720 Hz in the prior pass; rescaled by time and aligned to the
# eight-sample/two-packed-byte granularity required by the scanline scheduler.
def scaled8(v):
    return int(round((v * RATE / 15720.0) / 8.0)) * 8
# Original Pre-Battle Preparations loop used by the setup/map-select frontend.
# A shorter 35.959 s seam at source sample 565324 (15,720-Hz reference)
# matches the opening waveform exactly after ADPCM4 decode while keeping the
# title+setup+GAME resident cache below 2 MiB.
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
    'draw': 'draw.flac', 'trophy': 'trophy.flac', 'pause': 'pause.flac',
}
SFX_SOURCES = [
    ('BELL','bell.wav'), ('PICKUP','pickup.wav'),
    ('EXPLODE1','explode1.wav'), ('EXPLODE2','explode2.wav'), ('EXPLODE3','explode3.wav'),
    ('BOUNCE','bounce.wav'), ('KICK','kick.wav'), ('PLANT','plant.wav'),
    ('PAUSE','pause.wav'), ('SELECT','select.wav'), ('BACK','back.wav'),
    ('CURSOR','cursor.wav'), ('TELEPORT','teleport.wav'), ('CARTMOVE','cartmove.wav'),
    ('CARTSTOP','cartstop.wav'), ('JUMP','jump.wav'),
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

def enc8(raw: bytes):
    raw = align8(raw, True)
    packed = encode_precedent(raw, 2)
    if len(packed) < 2 or (len(packed)&1) or len(packed) > MAX_PACKED_BYTES:
        raise SystemExit(f'invalid scanline segment: {len(packed)} packed bytes')
    return packed, len(raw)

def find_boundary(raw: bytes, nominal: int, lo: int, hi: int) -> int:
    """Find an 8-sample boundary near nominal with a quiet/reset-friendly seam."""
    radius = RATE // 4
    a = max(lo+8, nominal-radius)
    b = min(hi-8, nominal+radius)
    a = (a+7)&~7; b &= ~7
    best = None
    for i in range(a,b+1,8):
        # Decoder resets to 128 on the next segment. Prefer center crossings and
        # low local slope; include previous sample so the old segment also ends quietly.
        score = abs(raw[i]-128)*5 + abs(raw[i-1]-128)*3 + abs(raw[i]-raw[i-1])*2
        if best is None or score < best[0]: best=(score,i)
    return best[1] if best else (nominal & ~7)

def split_raw(raw: bytes):
    raw = align8(raw, True)
    if len(raw) <= MAX_SEG_SAMPLES: return [raw]
    cuts=[0]
    pos=MAX_SEG_SAMPLES
    while len(raw)-cuts[-1] > MAX_SEG_SAMPLES:
        cut=find_boundary(raw, pos, cuts[-1], len(raw))
        if cut <= cuts[-1]: cut=cuts[-1]+MAX_SEG_SAMPLES
        cuts.append(cut)
        pos=cut+MAX_SEG_SAMPLES
    cuts.append(len(raw))
    return [raw[cuts[i]:cuts[i+1]] for i in range(len(cuts)-1)]

def pad_sector(b):
    if len(b)%SECTOR: b += bytes(SECTOR-(len(b)%SECTOR))

def append_segment(section, raw):
    packed, samples = enc8(raw)
    off=len(section); section += packed
    return (off,len(packed),samples,packed[0],packed[1])

def append_track(section, parts, loop_from=-1):
    # parts may already separate an intro from a loop body; each part may itself split.
    recs=[]
    for raw in parts:
        for seg in split_raw(raw): recs.append(append_segment(section,seg))
    return {'segments':recs,'loop_from':loop_from}

def decoded_seam(raw):
    # Long tracks are independently encoded in segments; the loop transition
    # resets the decoder, so center-level endpoints are the relevant seam test.
    if len(raw) > MAX_SEG_SAMPLES:
        return abs(raw[-1]-raw[0])
    packed,n=enc8(raw); dec=decode_precedent(packed,2,n)
    return abs(dec[-1]-dec[0])

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--data-dir',type=Path,required=True)
    ap.add_argument('--sfx-dir',type=Path,default=None)
    ap.add_argument('--voice-dir',type=Path,default=None)
    ap.add_argument('--output',type=Path,required=True)
    ap.add_argument('--header',type=Path,required=True)
    a=ap.parse_args()
    if a.sfx_dir is None: a.sfx_dir=a.data_dir.parent/'sfx'
    if a.voice_dir is None: a.voice_dir=a.data_dir.parent/'voice'

    pcm={k:decode_pcm(a.data_dir/v) for k,v in SOURCES.items()}
    sfx_pcm={k:trim_edges(decode_pcm(a.sfx_dir/f),True,AUX_TAIL_SAMPLES) for k,f in SFX_SOURCES}
    voice_pcm={k:trim_edges(decode_pcm(a.voice_dir/f),True,AUX_TAIL_SAMPLES) for k,f in VOICE_SOURCES}
    if any(not x for x in list(sfx_pcm.values())+list(voice_pcm.values())):
        raise SystemExit('an SFX/voice source became empty after trim')

    if SETUP_LOOP_END>len(pcm['setup']) or BOMB_LOOP_END>len(pcm['bomb']) or EXTREME_LOOP_END>len(pcm['extreme']):
        raise SystemExit('recovered loop point outside resampled source')
    # Dedicated title.flac is a one-shot. Remove only near-digital edge
    # silence; retain the normal 20 ms music tail for a click-free stop.
    title=align8(trim_edges(pcm['title'],True),True)
    setup=align8(pcm['setup'][SETUP_LOOP_START:SETUP_LOOP_END],False)
    bomb_intro=align8(pcm['bomb'][:BOMB_LOOP_START],False)
    bomb_loop=align8(pcm['bomb'][BOMB_LOOP_START:BOMB_LOOP_END],False)
    extreme_loop=align8(pcm['extreme'][EXTREME_LOOP_START:EXTREME_LOOP_END],False)
    pause_loop=align8(trim_edges(pcm['pause'],False),False)
    pregame=align8(trim_edges(pcm['pregame'],True),True)
    trophy=align8(trim_edges(pcm['trophy'],True),True)
    draw=align8(trim_edges(pcm['draw'],True),True)
    bomb_critical=align8(trim_edges(pcm['bomb_critical'],False)[:CRITICAL_SAMPLES],False)
    extreme_critical=align8(trim_edges(pcm['extreme_critical'],False)[:CRITICAL_SAMPLES],False)
    if len(bomb_critical)!=CRITICAL_SAMPLES or len(extreme_critical)!=CRITICAL_SAMPLES:
        raise SystemExit('Critical source shorter than exactly 60 seconds')

    # Loop-reset seams should remain bounded. Internal segment boundaries are
    # selected near center and are independently reset by design.
    for name,body in [('SETUP',setup),('BOMB',bomb_loop),('EXTREME',extreme_loop),('PAUSE',pause_loop)]:
        if decoded_seam(body)>24:
            raise SystemExit(f'{name} loop seam too large after 2-bit ADPCM reset')

    menu=bytearray(); game=bytearray(); s={}; v={}
    for key,_ in SFX_SOURCES:
        pm=append_segment(menu,sfx_pcm[key]); pg=append_segment(game,sfx_pcm[key])
        if pm!=pg: raise AssertionError('MENU/GAME SFX layout diverged')
        s[key]=pm
    sfx_used=len(menu)
    for key,_ in VOICE_SOURCES:
        pm=append_segment(menu,voice_pcm[key]); pg=append_segment(game,voice_pcm[key])
        if pm!=pg: raise AssertionError('MENU/GAME voice layout diverged')
        v[key]=pm
    common_used=len(menu); voice_used=common_used-sfx_used

    mt={}
    mt['TITLE']=append_track(menu,[title],-1)
    mt['SETUP']=append_track(menu,[setup],0)
    mt['PREGAME']=append_track(menu,[pregame],-1)
    mt['TROPHY']=append_track(menu,[trophy],-1)
    mt['DRAW']=append_track(menu,[draw],-1)
    mt['MENU_PAUSE']=append_track(menu,[pause_loop],0)
    menu_used=len(menu); pad_sector(menu)
    if len(menu)-menu_used < 8: raise SystemExit('MENU sector padding too small for cache signature')
    menu[-8:]=b'MBMENU5!'

    gt={}
    # Compute loop_from after any intro splitting.
    intro_recs=[]
    for seg in split_raw(bomb_intro): intro_recs.append(append_segment(game,seg))
    loop_start_index=len(intro_recs)
    loop_recs=[]
    for seg in split_raw(bomb_loop): loop_recs.append(append_segment(game,seg))
    gt['BOMB']={'segments':intro_recs+loop_recs,'loop_from':loop_start_index}
    gt['BOMB_CRITICAL']=append_track(game,[bomb_critical],-1)
    gt['EXTREME']=append_track(game,[extreme_loop],0)
    gt['EXTREME_CRITICAL']=append_track(game,[extreme_critical],-1)
    gt['GAME_PAUSE']=append_track(game,[pause_loop],0)
    game_used=len(game); pad_sector(game)
    if len(game)-game_used < 8: raise SystemExit('GAME sector padding too small for cache signature')
    game[-8:]=b'MBGAME5!'

    menu_source=HEADER; game_source=HEADER+len(menu); total=HEADER+len(menu)+len(game)
    h=bytearray(HEADER); h[:8]=b'MBADPCM4'
    struct.pack_into('<H',h,8,RATE)
    struct.pack_into('<II',h,12,menu_source,len(menu)); struct.pack_into('<II',h,20,game_source,len(game))
    struct.pack_into('<II',h,28,menu_used,game_used); struct.pack_into('<I',h,36,common_used)
    struct.pack_into('<H',h,40,len(SFX_SOURCES)); struct.pack_into('<H',h,42,len(VOICE_SOURCES))
    a.output.write_bytes(h+menu+game)

    lines=['/* Generated by tools/build_adpcm_music.py. */',
        f'#define MB_ADPCM_SAMPLE_RATE {RATE}U', f'#define MB_ADPCM_SAMPLES_PER_FRAME {SAMPLES_PER_FRAME}U',
        f'#define MB_ADPCM_MAX_SEGMENT_PACKED {MAX_PACKED_BYTES}UL', f'#define MB_ADPCM_FILE_BYTES {total}UL',
        f'#define MB_ADPCM_MENU_SOURCE_OFFSET {menu_source}UL', f'#define MB_ADPCM_MENU_BYTES {len(menu)}UL',
        f'#define MB_ADPCM_MENU_USED_BYTES {menu_used}UL', f'#define MB_ADPCM_GAME_SOURCE_OFFSET {game_source}UL',
        f'#define MB_ADPCM_GAME_BYTES {len(game)}UL', f'#define MB_ADPCM_GAME_USED_BYTES {game_used}UL',
        f'#define MB_ADPCM_COMMON_SFX_BYTES {sfx_used}UL', f'#define MB_ADPCM_COMMON_VOICE_BYTES {voice_used}UL',
        f'#define MB_ADPCM_COMMON_AUDIO_BYTES {common_used}UL', f'#define MB_ADPCM_SFX_COUNT {len(SFX_SOURCES)}U',
        f'#define MB_ADPCM_VOICE_COUNT {len(VOICE_SOURCES)}U', f'#define MB_ADPCM_CRITICAL_SAMPLES {CRITICAL_SAMPLES}UL']

    def emit_clip(prefix,rec):
        off,n,samples,f0,f1=rec
        lines.extend([f'#define MB_ADPCM_{prefix}_OFFSET {off}UL',f'#define MB_ADPCM_{prefix}_LENGTH {n}UL',
                      f'#define MB_ADPCM_{prefix}_SAMPLES {samples}UL',f'#define MB_ADPCM_{prefix}_FIRST0 0x{f0:02X}U',f'#define MB_ADPCM_{prefix}_FIRST1 0x{f1:02X}U'])
    for key,_ in SFX_SOURCES: emit_clip('SFX_'+key,s[key])
    for key,_ in VOICE_SOURCES: emit_clip('VOICE_'+key,v[key])

    def emit_track(prefix,t):
        recs=t['segments']; lf=t['loop_from']
        lines.append(f'#define MB_ADPCM_{prefix}_SEG_COUNT {len(recs)}U')
        lines.append(f'#define MB_ADPCM_{prefix}_LOOP_FROM {255 if lf<0 else lf}U')
        init=[]
        for off,n,samples,f0,f1 in recs:
            init.append(f'{{{off}UL,{n//2}U,0x{f0:02X}U,0x{f1:02X}U}}')
        lines.append(f'#define MB_ADPCM_{prefix}_SEGMENT_INIT {{ '+', '.join(init)+' }')
        lines.append(f'#define MB_ADPCM_{prefix}_TOTAL_SAMPLES {sum(r[2] for r in recs)}UL')
    for k in ['TITLE','SETUP','PREGAME','TROPHY','DRAW','MENU_PAUSE']: emit_track(k,mt[k])
    for k in ['BOMB','BOMB_CRITICAL','EXTREME','EXTREME_CRITICAL','GAME_PAUSE']: emit_track(k,gt[k])
    a.header.write_text('\n'.join(lines)+'\n')

    print(f'{a.output}: {total} bytes; direct scanline 2-bit ADPCM @ {RATE} Hz')
    print(f'  common SFX {sfx_used} bytes; voices {voice_used} bytes')
    print(f'  MENU {menu_used} used / {len(menu)} padded')
    print(f'  GAME {game_used} used / {len(game)} padded')
    for name,t in list(mt.items())+list(gt.items()):
        print(f'  {name:16} {len(t["segments"])} segment(s), loop_from={t["loop_from"]}, {sum(r[2] for r in t["segments"])/RATE:.3f}s')

if __name__=='__main__': main()
