"""Shared MK3/UMK3 dumb-animator fire and torch tables from disc overlays."""
import struct
from PIL import Image
from psx_backgrounds import OVERLAY_BASE,BAKLIST


def recover(arena):
    # Entry tables and heap arguments verified against calla_city and
    # temple_calla in the supplied executable overlays, following UMK3 source.
    if arena.index==3:
        table,heap,source=0x801a59e4,0x48,'BKGDCITY.C:burn_table/create_dumb_animators'
        assert arena.word(0x801a58cc-OVERLAY_BASE)==0x248459e4
        assert arena.word(0x801a58a8-OVERLAY_BASE)==0x261077b8
    elif arena.index==8:
        table,heap,source=0x801a8dd0,0,'BKGDTEMP.C:tony_candle_table/create_dumb_animators'
        assert arena.word(0x801a8d4c-OVERLAY_BASE)==0x24848dd0
    else:return None
    entries=[];pos=table-OVERLAY_BASE
    while arena.word(pos)&65535:
        flags,x,y,script,drawlist=struct.unpack_from('<Hhh2xII',arena.data,pos);pos+=16
        assert drawlist in BAKLIST
        entries.append(dict(rate=flags&32767,flip=bool(flags&32768),x=x,y=y,
            script=script-OVERLAY_BASE,plane=BAKLIST.index(drawlist)))
    expected=[(5,81,160,False)] if arena.index==3 else [(4,215,41,False),(4,335,41,False),(4,623,41,True),(4,742,41,True)]
    assert [(e['rate'],e['x'],e['y'],e['flip']) for e in entries]==expected
    script=entries[0]['script'];frames=[];pos=script;seen=set()
    for _ in range(64):
        if pos in seen:assert pos==script;break
        seen.add(pos);value=arena.word(pos);pos+=4
        if value==1:pos=heap+arena.word(pos)
        elif value>15:frames.append(heap+value)
        else:raise ValueError(('Unexpected arena animation command',value))
    else:raise ValueError('Arena animation did not loop')
    assert len(frames)==(8 if arena.index==3 else 6)
    assert len({(e['script'],e['rate'],e['plane']) for e in entries})==1
    palette=arena.palette(arena.word(frames[0]+12));images=[];origins=[]
    for frame in frames:
        pointer,w,h,x,y=struct.unpack_from('<IHHhh',arena.data,frame)
        page,u,v,_=struct.unpack_from('<4H',arena.data,heap+pointer)
        assert page<len(arena.pages) and u+w<=256 and v+h<=256
        assert (v+h-1)*256+u+w<=arena.page_lengths[page]
        pixels=arena.pages[page][v:v+h,u:u+w];assert pixels.max()<len(palette)
        images.append(Image.fromarray(palette[pixels]));origins.append((w,h,x,y))
    return dict(source=source,table=hex(table),heap=heap,entries=entries,frames=frames,
        rate=entries[0]['rate'],count=len(frames),phase_at_entry=1,plane=entries[0]['plane'],
        images=images,origins=origins)


def image(arena,effect,phase):
    """Keep the initial image anchor, as MKANI animate/ganiof/flip_single do."""
    canvas=Image.new('RGBA',(512,272));first=effect['origins'][0]
    w,h,xoff,yoff=effect['origins'][phase]
    for entry in effect['entries']:
        image=effect['images'][phase]
        anchor=(w-xoff-1) if entry['flip'] else xoff
        x=entry['x']+first[2]-anchor
        y=entry['y']+first[3]-yoff
        if entry['flip']:image=image.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
        world=arena.worlds[arena.draw_world[entry['plane']]]
        canvas.alpha_composite(image,(x-world+96,y-arena.ceiling))
    return canvas
