#!/usr/bin/env python3
"""Build MegaBomber's external multi-song MUSIC.DAT.

Original SPC-derived arrangements supply title, setup, both gameplay themes and
their critical versions, draw, trophy and winner. Pregame and pause cues retain
their existing arrangements. Source sequences keep explicit statuses; the shared
SPI RAM image packs simultaneous channels and uses note running status.
"""
from pathlib import Path
import argparse
import json
from music_format import pack,events as music_events


def apply_menu_mix(label,raw,profile):
    """Apply the title/menu balance and the menu's decaying sine program.

    Always transform the original sequence, so repeated builds cannot multiply
    the drum attenuation or progressively shorten/rewrite the score.
    """
    result=bytearray(raw)
    programs=[0]*5
    for event in music_events(raw):
        payload=event.payload
        if payload[0]&240==0xC0:
            programs[payload[0]&15]=profile['setup_program_map'].get(str(payload[1]),payload[1])if label=='SETUP'else payload[1]
        if label=='TITLE' and payload[0]==0x93 and payload[2]:
            result[event.data_offset+1]=max(1,(payload[2]*profile['title_percussion_percent']+50)//100)
        elif label=='SETUP' and payload[0]==0x93 and payload[2]:
            result[event.data_offset+1]=max(1,(payload[2]*profile.get('setup_percussion_percent',100)+50)//100)
        elif payload[0]&240==0x90 and payload[0]&15!=3 and payload[2]:
            percent=profile.get('tonal_velocity_percent',{}).get(label,100)
            velocity=max(1,min(127,(payload[2]*percent+50)//100))
            percent=profile.get('program_velocity_percent',{}).get(label,{}).get(str(programs[payload[0]&15]),100)
            result[event.data_offset+1]=max(1,min(127,(velocity*percent+50)//100))
        elif label=='SETUP' and payload[0]&240==0xC0:
            result[event.data_offset]=profile['setup_program_map'].get(str(payload[1]),payload[1])
    mixed=bytes(result)
    if label=='SETUP' and profile.get('setup_gap_repeat'):
        mixed=add_menu_gap_repeats(mixed,profile['setup_gap_repeat'])
    return mixed


def plan_menu_gap_repeats(raw,settings):
    """Repeat existing pluck echoes only in unused parts of their own voice.

    Existing note tails, other instruments and program changes take priority.
    A later added repeat may shorten an earlier added repeat, never a source
    note. The score already includes some second/third source delay voices.
    """
    rows=list(music_events(raw));channel=settings['channel'];patch=settings['patch']
    voice=[e for e in rows if e.payload[0]!=255 and e.payload[0]&15==channel]
    occupied=[];sources=[];program=0;held=None
    for e in voice:
        p=e.payload
        if p[0]&240==0xC0:program=p[1]
        elif p[0]&240==0x90:
            if held is not None:occupied.append((held,e.frame));held=None
            if p[2]:
                held=e.frame
                if program==patch:sources.append(e)
    finish=rows[-1].frame
    if held is not None:occupied.append((held,finish))
    repeats=[]
    for source in sources:
        start=source.frame+settings['delay_frames']
        if start>=finish or any(a<=start<b for a,b in occupied):continue
        program=0
        for e in voice:
            if e.frame>start:break
            if e.payload[0]&240==0xC0:program=e.payload[1]
        if program!=patch:continue
        end=min(start+settings['duration_frames'],
                min((e.frame for e in voice if e.frame>start),default=finish))
        if end-start<settings['minimum_frames']:continue
        if repeats and repeats[-1]['end_frame']>start:
            if start-repeats[-1]['frame']<settings['minimum_frames']:continue
            repeats[-1]['end_frame']=start
        repeats.append({'source_frame':source.frame,'frame':start,'end_frame':end,
                        'note':source.payload[1],
                        'velocity':max(1,(source.payload[2]*settings['velocity_percent']+50)//100)})
    return repeats


def add_menu_gap_repeats(raw,settings):
    rows=[(e.frame,1,i,e.payload)for i,e in enumerate(music_events(raw))]
    channel=settings['channel']
    for i,repeat in enumerate(plan_menu_gap_repeats(raw,settings)):
        # Stop before the next source event; start after any same-frame stop.
        rows.append((repeat['frame'],2,i,note(channel,repeat['note'],repeat['velocity'])))
        rows.append((repeat['end_frame'],0,i,note(channel,repeat['note'],0)))
    rows.sort(key=lambda e:e[:3]);out=bytearray([raw[0]])
    for i,(frame,_,_,payload)in enumerate(rows):
        out.extend(payload)
        if payload==b'\xff\x2f':continue
        delta=rows[i+1][0]-frame if i+1<len(rows)else 0
        assert 0<=delta<=255
        out.append(delta)
    return bytes(out)


def pc(ch, patch):
    return bytes((0xC0 | ch, patch))


def cc(ch, ctl, val):
    return bytes((0xB0 | ch, ctl, val))


def note(ch, key, vel):
    return bytes((0x90 | ch, key, vel))


def marker(ch):
    return bytes((0xFF, 0x06, 0x01, ord(ch)))


def encode_events(events, end_frame, loop=False):
    """Encode absolute-frame events using the game's one-byte delta stream."""
    ev = list(events)
    if loop:
        # The sound engine stores loopStart at the delta immediately after S.
        # E resets to that address before consuming its own dummy delta.
        ev.insert(0, (0, marker('S')))
        ev.append((end_frame, marker('E')))
    ev = sorted(enumerate(ev), key=lambda p: (p[1][0], p[0]))

    # Insert a silent controller only across an actual long gap. Unconditional
    # 240-frame padding bloated the nearly-full 36-KiB music image.
    expanded=[]
    for index,item in ev:
        if expanded:
            cursor=expanded[-1][1][0]
            while item[0]-cursor>255:
                cursor+=240
                expanded.append((-1,(cursor,cc(3,100,0))))
        expanded.append((index,item))
    if expanded:
        cursor=expanded[-1][1][0]
        while end_frame-cursor>255:
            cursor+=240
            expanded.append((-1,(cursor,cc(3,100,0))))
    ev=expanded

    out = bytearray((0,))  # StartSong skips the song's initial delta byte.
    for n, (_, (frame, payload)) in enumerate(ev):
        out.extend(payload)
        next_frame = ev[n + 1][1][0] if n + 1 < len(ev) else end_frame
        delta = next_frame - frame
        if not 0 <= delta <= 255:
            raise ValueError(f"delta {delta} at frame {frame} is not one byte")
        out.append(delta)

    if not loop:
        out.extend((0xFF, 0x2F))
    return bytes(out)


def setup_events():
    e = [(0, pc(0, 0)), (0, pc(1, 1)), (0, pc(2, 2))]
    for ch in range(4):
        e.append((0, cc(ch, 100, 0)))
    return e


def build_pregame():
    e = setup_events()

    # Compact synth transcription/arrangement of the supplied
    # the canonical data/music/ready.flac cue.
    melody = [
        84,83,83,83,84,75,75,76,79,78,79,78,
        79,71,71,72,72,73,67,76,79,75,75,76,
        76,76,72,71,71,71,71,71,71,71,71,
    ]
    bass = [
        47,48,48,50,43,43,43,45,45,46,46,42,
        43,43,43,44,43,43,43,42,41,42,42,43,
        42,43,43,41,43,43,43,43,43,43,43,
    ]

    for i, m in enumerate(melody):
        f = i * 6
        e.append((f, note(0, m, 54 if i < 28 else 46)))
        e.append((f, note(2, bass[i], 72 if i < 28 else 60)))
        if i < 28 and (i & 1) == 0:
            harmony = m - (12 if i in (0,4,8,10,12,20) else 7)
            if harmony < 48:
                harmony = m - 12
            e.append((f, note(1, harmony, 42)))

    for f in range(0, 168, 6):
        e.append((f, note(3, 18, 36)))
    for f in range(0, 168, 24):
        e.append((f, note(3, 12, 68)))
    for f in range(12, 168, 24):
        e.append((f, note(3, 14, 62)))

    e += [(168, note(0, 71, 58)), (168, note(1, 67, 44)),
          (168, note(2, 43, 70)), (168, note(3, 12, 72)),
          (180, note(3, 14, 55))]
    return encode_events(e, 270, loop=False)


def build_pause():
    """Use the same two source-derived pause patches as the game's FX path."""
    e=[(0,note(ch,60,0))for ch in range(5)]
    e += [(0,pc(4,16)),(0,pc(1,39)),(0,note(4,80,110)),(0,note(1,80,110)),
          (73,note(4,80,0)),(73,note(1,80,0))]
    return encode_events(e,74,loop=False)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--stage', default='data/STAGE.DAT', help='Legacy argument retained for existing build commands')
    ap.add_argument('--output', default='data/MUSIC.DAT')
    ap.add_argument('--header', default='data/music_stream.inc')
    args = ap.parse_args()

    pregame = build_pregame()
    pause = build_pause()
    sequences=Path(__file__).resolve().parents[1]/'data/music/sequences'
    if (sequences/'PREGAME.DAT').exists():pregame=(sequences/'PREGAME.DAT').read_bytes()
    songs={'TITLE':b'','SETUP':b'','PREGAME':pregame,'TROPHY':b'',
           'DRAW':b'','PAUSE':pause,'STAGE':b''}
    for label in ('TITLE','SETUP','TROPHY','DRAW','STAGE','STAGE_CRITICAL',
                  'STAGE_ALT','STAGE_ALT_CRITICAL','MATCHWIN'):
        songs[label]=(sequences/f'{label}.DAT').read_bytes()
    profile_path=Path(__file__).resolve().parents[1]/'data/music/menu_title_envelopes.json'
    if profile_path.exists():
        profile=json.loads(profile_path.read_text())
        songs={name:apply_menu_mix(name,data,profile)for name,data in songs.items()}
    songs={name:pack(data)for name,data in songs.items()}
    combined=b''.join(songs.values())
    if len(combined)>72*512:
        raise SystemExit(f'MUSIC.DAT ({len(combined)} bytes) exceeds its 36K slot')
    Path(args.output).write_bytes(combined)
    header='/* Generated by tools/build_music.py from original SPC sequences. */\n'
    offset=0
    for label,data in songs.items():
        header+=f'#define {label}_SONG_OFFSET {offset}U\n#define {label}_SONG_LENGTH {len(data)}U\n'
        offset+=len(data)
    header+=f'#define MUSIC_STREAM_LENGTH {len(combined)}U\n'
    Path(args.header).write_text(header,encoding='ascii')
    print(' '.join(f'{k}={len(v)}' for k,v in songs.items()),f'total={len(combined)}')


if __name__ == '__main__':
    main()
