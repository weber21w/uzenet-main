"""Append Saturn music and profile-specific effects to the SPI graphics pack."""
import json, math, subprocess, os, struct
import export_walk as graphics
from export_walk import ROOT, OUT, HEIGHT
from audio_encode4 import encode4_continuous
from audio_codec import encode_precedent

RATE=15180
blob=bytearray((OUT/'WALK.DAT').read_bytes())
from export_music_banks import generate as music_banks,MUSIC_SLOT
segments,tracks,music_sizes=music_banks(ROOT,OUT)
loop_from=tracks[0][2]
sfx_clips=[]
if os.environ.get('SFA2_FIFO')=='1':
    from export_sfx import export
    from sfx_sequences import runtime_clip
    catalog=export()
    omitted=[] if os.environ.get('SFA2_FULL_ROSTER','0')=='1' else ['Rose','Sodom','Rolento']
    shared={}
    for clip in catalog['clips']:
        if clip['fighter'] in omitted:continue
        # Every supplied clip stays in the audition catalog; runtime IDs are
        # resolved by semantic tables, so unused audition payloads need no RAM.
        if clip.get('event') is None and not clip.get('events'):continue
        clip,data=runtime_clip(clip,catalog,ROOT/'build/sfx',RATE)
        assert len(data)==clip['bytes']
        # Keep numeric identities/descriptors while sharing identical payloads.
        # Full audition exports and source WAVs remain independent of this pack.
        if data not in shared:shared[data]=len(blob);blob.extend(data)
        clip=dict(clip,offset=shared[data]);sfx_clips.append(clip)
    # The supplied Misc/super_level.wav is packed by export_announcer_bank.
    # Its old synthetic predecessor has no runtime users; do not pack it too.
    announcer_id=len(sfx_clips)
    # Announcer files are exported separately into their permanent SPI bank.
    assert len(sfx_clips)<255
    for index,clip in enumerate(sfx_clips):clip['id']=index
    first=sfx_clips[0]
    sfx_offset=first['offset'];sfx=bytes(blob[sfx_offset:sfx_offset+first['bytes']])
else:
    # Preserve the historical direct-SPI trial's synthetic impact.
    raw=bytes(max(0,min(255,round(128+80*math.exp(-i/650)*math.sin(i*.43)))) for i in range(4096))
    sfx=encode_precedent(raw,2);sfx_offset=len(blob);blob.extend(sfx)
audio_descriptor_offset=len(blob)
for c in sfx_clips:blob.extend(struct.pack('<IHBB',c['offset'],c['pairs'],c['first0'],c['first1']))
assert len(blob)<0x3d0000,'Audio collides with the stage framebuffers'
(OUT/'WALK.DAT').write_bytes(blob)
p=OUT/'assets.h';s=p.read_text();s=s.replace(f'#define WALK_ASSET_BYTES {graphics.meta["asset_bytes"]}UL',f'#define WALK_ASSET_BYTES {len(blob)}UL');p.write_text(s)
meta=json.loads((OUT/'assets.json').read_text());meta.update(audio_tracks=tracks,audio_music_sizes=music_sizes,audio_music_slot=MUSIC_SLOT,audio_descriptor_offset=audio_descriptor_offset,asset_bytes=len(blob),audio_segments=segments,audio_sample_rate=RATE,audio_loop_from=loop_from,audio_sfx_offset=sfx_offset,audio_sfx_clips=sfx_clips,audio_sfx_bytes=sum(c["bytes"] for c in sfx_clips) if sfx_clips else len(sfx))
if os.environ.get('SFA2_FIFO')=='1':meta['audio_omitted_fighters']=omitted
(OUT/'assets.json').write_text(json.dumps(meta,indent=2))
rows=','.join('{%dUL,%d}'%(s['offset'],s['quads']) for s in segments)
(OUT/'audio_assets.h').write_text(f'#define AUDIO_SEGMENTS {{{rows}}}\n#define AUDIO_SEGMENT_COUNT {len(segments)}\n#define AUDIO_LOOP_FROM {loop_from}\n#define AUDIO_SFX_OFFSET {sfx_offset}UL\n#define AUDIO_SFX_PAIRS {len(sfx)//2}\n#define AUDIO_SFX_FIRST0 {sfx[0]}\n#define AUDIO_SFX_FIRST1 {sfx[1]}\n')

with (OUT/'audio_assets.h').open('a') as f:
    f.write('#define AUDIO_TRACKS {'+','.join('{'+','.join(map(str,r))+'}' for r in tracks)+'}\n')

if sfx_clips:
    entries=','.join('{%dUL,%d,%d,%d}'%(c['offset'],c['pairs'],c['first0'],c['first1']) for c in sfx_clips)
    with (OUT/'audio_assets.h').open('a') as f:
        f.write(f'#define AUDIO_DESCRIPTOR_OFFSET {audio_descriptor_offset}UL\n')
        f.write(f'#define AUDIO_ANNOUNCER_BASE {announcer_id}\n')
        f.write(f'#define AUDIO_SFX_COUNT {len(sfx_clips)}\n#define AUDIO_SFX_CLIPS {{{entries}}}\n')

    # Semantic lookup never depends on filename sort order. 255 means unmapped.
    events=('fireball','uppercut','tatsu','defeat','hit1','hit2','hit3','throw_escape','super','selection','intro','victory','victory2','taunt','throw','crusher','raging','teleport')
    voice_rows=[]
    for fighter in [f['name'] for f in json.loads((ROOT/'assets/fighters.json').read_text())]:
        row=[]
        for event in events:
            matches=[c['id'] for c in sfx_clips if c['fighter']==fighter and (c['event']==event or event in c.get('events',[]))]
            assert len(matches)<=1,(fighter,event,matches)
            if not matches and event=='victory2':matches=[c['id'] for c in sfx_clips if c['fighter']==fighter and c['event']=='victory']
            row.append(matches[0] if matches else 255)
        voice_rows.append(row)
    voice_offset=len(blob)
    blob.extend(bytes(v for row in voice_rows for v in row))
    (OUT/'WALK.DAT').write_bytes(blob)
    meta['asset_bytes']=len(blob);meta['audio_voice_offset']=voice_offset
    with (OUT/'audio_assets.h').open('a') as f:
        f.write(f'#define AUDIO_VOICE_OFFSET {voice_offset}UL\n')
        f.write('#define AUDIO_VOICE_CLIPS {'+','.join('{'+','.join(map(str,r))+'}' for r in voice_rows)+'}\n')
    meta['audio_voice_events']=list(events);meta['audio_voice_ids']=voice_rows
    (OUT/'assets.json').write_text(json.dumps(meta,indent=2))
