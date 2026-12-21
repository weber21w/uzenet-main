"""Place scene music outside both preloaded fighter banks and stage music.

Borrow inactive selection music and title-call storage, plus the unused tail
of the VS bank. Keep VS music intact and restore selection music on return.
"""
import json,re,struct
from fmv_resident import refresh
def generate(out,meta):
    assert 'story_music_layout'not in meta
    size=meta['audio_segments'][meta['audio_tracks'][22][0]]['quads']*4
    first=meta['audio_frontend_music_slot'] if 'audio_frontend_music_slot'in meta else 0x340000
    title=next(p[1]for p in meta['boot_plan'][:4]if p[2]==45468)
    third=0x380000+25600
    assert size*2<=meta['archive_music'][18][1]
    assert size<=45468 and third+size<=meta['menu_idle_slot']
    addresses=[first,first+size,title,third]
    begin=meta['audio_tracks'][22][0]
    data=bytearray((out/'WALK.DAT').read_bytes())
    for i,address in enumerate(addresses):
        segment=meta['audio_segments'][begin+i];segment['offset']=address
        struct.pack_into('<IH',data,meta['archive_audio_directory']+(begin+i)*6,address,segment['quads'])
    meta['story_music_layout']=dict(segment_bytes=size,addresses=addresses,
        selection_music_reloaded_on_return=True,preloaded_fighter_and_stage_banks_preserved=True)
    file=out/'audio_assets.h';text=file.read_text()
    values='{'+','.join('{%dUL,%d}'%(s['offset'],s['quads'])for s in meta['audio_segments'])+'}'
    text,n=re.subn(r'(?m)^#define AUDIO_SEGMENTS .*$', '#define AUDIO_SEGMENTS '+values,text);assert n==1
    file.write_text(text)
    with(out/'dialogue_assets.h').open('a')as f:
        for key,value in dict(DIALOGUE_MUSIC_FIRST_SLOT=first,DIALOGUE_MUSIC_SECOND_SLOT=title,
            DIALOGUE_MUSIC_THIRD_SLOT=third,DIALOGUE_MUSIC_SEGMENT_BYTES=size,
            DIALOGUE_RESTORE_MUSIC_DISK=meta['archive_music'][18][0],
            DIALOGUE_RESTORE_MUSIC_BYTES=2*size).items():
            f.write(f'#define {key} {value}UL\n')
    data,report=refresh(data,meta)
    (out/'WALK.DAT').unlink();(out/'WALK.DAT').write_bytes(data)
    (out/'assets.json').write_text(json.dumps(meta,indent=2)+'\n')
    (out/'fmv-resident-checks.json').write_text(json.dumps(report,indent=2)+'\n')
    return meta
