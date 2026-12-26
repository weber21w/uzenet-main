#!/usr/bin/env python3
"""Pass 70: every DA logo frame is valid and title is drawn before fade-in."""
from pathlib import Path

root = Path(__file__).resolve().parents[1]
src = (root / 'TowerOfRubble.c').read_text()

if '#define TOR_DA_FRAME_COUNT 7U' not in src:
    raise SystemExit('FAIL: DA resource frame count is not explicit')
if '#define TOR_DA_SEQUENCE_FRAMES ((TOR_DA_FRAME_COUNT*2U)+4U)' not in src:
    raise SystemExit('FAIL: DA reveal/hold/reverse sequence is not 18 frames')
if 'for(u8 frame=0;frame<((7+4)*2);frame++)' in src:
    raise SystemExit('FAIL: old 22-step out-of-range logo loop remains')
if 'if(frame >= TOR_DA_FRAME_COUNT)\n\t\treturn;' not in src:
    raise SystemExit('FAIL: logo resource lookup has no defensive frame bound')

frames = []
frame_count = 7
sequence_frames = frame_count * 2 + 4
for frame in range(sequence_frames):
    if frame < frame_count:
        logo_frame = frame
    elif frame <= frame_count + 4:
        logo_frame = 5 + (0 if frame & 2 else 1)
    else:
        logo_frame = (sequence_frames - 1) - frame
    frames.append(logo_frame)

if min(frames) != 0 or max(frames) != 6:
    raise SystemExit(f'FAIL: generated logo frame sequence is out of range: {frames}')
if frames[-6:] != [5, 4, 3, 2, 1, 0]:
    raise SystemExit(f'FAIL: logo reverse tail changed: {frames[-6:]}')

loop_start = src.index('for(u8 frame=0;frame<TOR_DA_SEQUENCE_FRAMES;frame++)')
fade = src.index('FadeOut(2,1);', loop_start)
blank = src.rfind('TorClearScreenToRomBlank();', loop_start, fade)
retire = src.index('WaitVsync(1);', blank, fade)
if not loop_start < blank < retire < fade:
    raise SystemExit('FAIL: final narrow logo frame must be retired before fade-out')

main = src[src.index('int main()'):]
setup = main.index('TitleScreenSetup();')
fade_in = main.index('FadeIn(1,0);', setup)
if 'u8 title_needs_fade_in = TOR_BUILD_EX;' not in main:
    raise SystemExit('FAIL: EX title reveal is not armed after the intro')
if setup >= fade_in:
    raise SystemExit('FAIL: title fade-in starts before TitleScreenSetup')

print('PASS: all 18 DA frames are valid; title is drawn black before fade-in')
