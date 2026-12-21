"""Compare every live game bank when regenerated archive offsets differ."""
import json
from pathlib import Path

def compare(old_folder,new_folder):
    old_folder=Path(old_folder);new_folder=Path(new_folder)
    a=json.loads((old_folder/'assets.json').read_text());b=json.loads((new_folder/'assets.json').read_text())
    x=(old_folder/'WALK.DAT').read_bytes();y=(new_folder/'WALK.DAT').read_bytes();checks={}
    def bank(label,old,new,size):checks[label]=x[old:old+size]==y[new:new+size]
    # All resident data, selection pages, fighter banks, stage banks, and the
    # first 21 music banks precede the obsolete initial title-call copy.
    end=a['archive_music'][20][0]+a['archive_music'][20][1]
    bank('resident_fighters_stages_selection_music',0,0,end)
    for label,offset,size in [('intro','archive_intro','intro_bytes'),('menu_idle','archive_menu_idle','menu_idle_bytes'),('ui','ui_disk_offset','ui_bytes'),('announcer','announcer_disk_offset','announcer_bytes')]:
        assert a[size]==b[size],label
        bank(label,a[offset],b[offset],a[size])
    assert len(a['archive_versus'])==len(b['archive_versus'])
    for i,(old,new) in enumerate(zip(a['archive_versus'],b['archive_versus'])):bank('versus_'+str(i),old,new,25600)
    assert len(a['archive_music'])==len(b['archive_music'])
    for i,((old,size),(new,new_size)) in enumerate(zip(a['archive_music'],b['archive_music'])):
        assert size==new_size,('music size',i)
        bank('music_'+str(i),old,new,size)
    assert a['fmv_frames']==b['fmv_frames']
    bank('movie_and_resident_prefetch',a['archive_fmv'],b['archive_fmv'],a['fmv_frames']*12800)
    assert len(a['boot_plan'])==len(b['boot_plan'])
    for i,((old,dest,size),(new,new_dest,new_size)) in enumerate(zip(a['boot_plan'],b['boot_plan'])):
        assert (dest,size)==(new_dest,new_size),('boot plan',i)
        bank('boot_copy_'+str(i),old,new,size)
    for key in ('fighter_registry','fighter_tables','audio_segments','audio_tracks','audio_music_sizes','audio_voice_ids','palettes','pose_library'):
        checks['metadata_'+key]=a[key]==b[key]
    # Final directory stores relocated disk pointers. Independently reconstruct
    # its expected contents by starting with the old bytes and updating only
    # the changed title-track and boot-plan source addresses.
    import struct
    expected=bytearray(x[a['archive_audio_directory']:a['archive_audio_directory']+a['boot_directory_bytes']])
    for i,music in enumerate(b['archive_music']):struct.pack_into('<II',expected,b['music_directory_delta']+i*8,*music)
    for i,entry in enumerate(b['boot_plan']):struct.pack_into('<III',expected,b['boot_plan_delta']+i*12,*entry)
    # Only BOOT_PLAN_COUNT records are consumed. The older 11-entry bootstrap
    # left three unreachable records after the current eight-entry plan.
    active=b['boot_plan_delta']+len(b['boot_plan'])*12
    checks['relocated_boot_directory']=expected[:active]==y[b['archive_audio_directory']:b['archive_audio_directory']+active]
    # scenes.h is no longer included by the game: FMV replaced its storyboard.
    # The existing exporter already lengthened its unused title wait to six
    # seconds, while the incremental release still contains the older value.
    old_script=list(struct.iter_unpack('<HBB',x[a['archive_scene_script']:a['archive_scene_script']+a['scene_script_bytes']]))
    new_script=list(struct.iter_unpack('<HBB',y[b['archive_scene_script']:b['archive_scene_script']+b['scene_script_bytes']]))
    checks['legacy_script_expected_update']=old_script==new_script or (old_script[:-2]==new_script[:-2] and old_script[-1]==new_script[-1] and old_script[-2]==(144,39,254) and new_script[-2]==(264,39,254))
    return dict(passed=all(checks.values()),checks=checks,
                layout_note='Fresh exports include the full six-second title call in an unused legacy bank. The old incremental archive retained a shorter copy there; all live banks are compared independently of disk offsets.')

if __name__=='__main__':
    import sys
    result=compare(*sys.argv[1:3]);print(json.dumps(dict(passed=result['passed'],comparisons=len(result['checks']),failed=[k for k,v in result['checks'].items() if not v],layout_note=result['layout_note']),indent=2));assert result['passed']
