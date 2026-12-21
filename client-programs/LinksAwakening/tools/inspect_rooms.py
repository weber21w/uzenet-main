"""Validate generated packs and build visual catalogs and SPI budget reports."""
from collections import defaultdict
import hashlib
import html
import json
import struct
from PIL import Image, ImageDraw
from compile_rooms import ROOT, OUT
from room_pack import read_pack, render_pack
from room_assets import rgb555


def inspect():
    manifest=json.loads((OUT/'manifest.json').read_text())
    tracks=json.loads((ROOT/'default/music/manifest.json').read_text())['tracks']
    largest=max(tracks,key=lambda t:t['bytes'])
    area=defaultdict(list); checked_pixels=0; animation_events=0
    ow=Image.new('RGB',(2560,2048),(32,32,32))
    index_rows=[]; samples=[]
    for row in manifest['rooms']:
        name=row['name']; data=(OUT/'packs'/f'{name}.RPK').read_bytes()
        assert hashlib.sha256(data).hexdigest()==row['sha256'],name
        pack=read_pack(data)
        image=render_pack(pack)
        reference=Image.open(OUT/'reference'/f'{name}.png').convert('RGB')
        assert image.tobytes()==reference.tobytes(),name
        checked_pixels+=160*128
        # A loop must re-establish all cells changed in that loop, regardless
        # of their previous value. This catches missing wrap/reset patches.
        events=pack['events']; loop=pack['loop_frame']
        changed={cell for f,ps in events if f>=loop for cell,_ in ps}
        reset={cell for f,ps in events if f==loop for cell,_ in ps}
        assert changed<=reset,name
        animation_events+=len(events)
        assert render_pack(pack,loop).tobytes()==render_pack(pack,pack['source_frames']).tobytes(),name
        area[row['group'],row['map_id']].append(row)
        if row['group']==0:
            ow.paste(image,(row['room']%16*160,row['room']//16*128))
        index_rows.append(f'<tr><td><a href="reference/{name}.png">{name}</a></td>'
            f'<td>{row["background_patterns"]}</td><td>{len(row["placed_entities"])}</td>'
            f'<td>{row["pack_bytes"]:,}</td><td>{row["music_id"]:02X}</td>'
            f'<td>{row["spi_bytes_with_default_music"]:,}</td>'
            f'<td><a href="packs/{name}.RPK">RPK</a> / <a href="uzebox/{name}.png">DAC preview</a></td></tr>')
    ow.save(OUT/'overworld.png')
    budgets=[]
    for (group,map_id),rooms in sorted(area.items()):
        worst=max(rooms,key=lambda r:r['spi_bytes_with_default_music'])
        budgets.append(dict(group=group,map_id=map_id,contexts=len(rooms),
            largest_pack=max(r['pack_bytes'] for r in rooms),
            worst_default_music_room=worst['name'],
            worst_default_music_bytes=worst['spi_bytes_with_default_music'],
            largest_track_stress_bytes=max(r['pack_bytes'] for r in rooms)+largest['bytes']))
        if group:
            # Contact sheets retain the identity of duplicate/contextual rooms.
            sheet=Image.new('RGB',(8*168,((len(rooms)+7)//8)*152),(28,28,28))
            draw=ImageDraw.Draw(sheet)
            for i,row in enumerate(rooms):
                x=i%8*168; y=i//8*152
                draw.text((x,y),row['name'],fill='white')
                sheet.paste(Image.open(OUT/'reference'/f'{row["name"]}.png'),(x,y+16))
            sheet.save(OUT/f'area_{group}_{map_id:02X}.png')
    stress=sorted(manifest['rooms'],key=lambda r:r['background_patterns'],reverse=True)[:8]
    for row in manifest['rooms']:
        if row['name'] in ('0_A2_00_0','0_B3_00_0','1_22_01_0','2_B5_10_0','3_0A_FF_0'):
            samples.append(row)
    samples+=stress[:3]
    board=Image.new('RGB',(3*336,((len(samples)+2)//3)*288),(28,28,28)); draw=ImageDraw.Draw(board)
    for i,row in enumerate(samples):
        x=i%3*336; y=i//3*288
        draw.text((x,y),f'{row["name"]} | {row["background_patterns"]} patterns | {row["pack_bytes"]:,} B',fill='white')
        board.paste(Image.open(OUT/'reference'/f'{row["name"]}.png').resize((320,256),Image.Resampling.NEAREST),(x,y+20))
    board.save(OUT/'samples.png')
    mabe=read_pack((OUT/'packs/0_A2_00_0.RPK').read_bytes())
    render_pack(mabe).resize((480,384),Image.Resampling.NEAREST).save(OUT/'mabe-animation.gif',
        save_all=True,append_images=[render_pack(mabe,f).resize((480,384),Image.Resampling.NEAREST) for f in range(4,256,4)],
        duration=67,loop=0)
    # Native sprite indices shown using palette 0. Entity-specific palettes and
    # OAM assembly are deliberately not guessed by this storage inspector.
    sprite=mabe['parts']['sprites_4bpp']; pal=rgb555(mabe['parts']['palettes_rgb555'][64:72])
    sheet=Image.new('RGB',(16*8,8*8),(48,48,48))
    for tile in range(128):
        values=[c for v in sprite[tile*32:tile*32+32] for c in (v>>4,v&15)]
        patch=Image.new('RGB',(8,8)); patch.putdata([(48,48,48) if c==0 else pal[c] for c in values])
        sheet.paste(patch,(tile%16*8,tile//16*8))
    sheet.resize((768,384),Image.Resampling.NEAREST).save(OUT/'mabe-sprite-sheet.png')
    report=dict(passed=True,packs=len(manifest['rooms']),reference_pixels_checked=checked_pixels,
        animation_events_checked=animation_events,areas=budgets,
        largest_music_track=dict(id=largest['id'],bytes=largest['bytes']),
        max_pack=max(r['pack_bytes'] for r in manifest['rooms']),
        max_with_default_music=max(r['spi_bytes_with_default_music'] for r in manifest['rooms']),
        max_with_largest_music=max(r['pack_bytes'] for r in manifest['rooms'])+largest['bytes'],
        largest_backgrounds=[{k:r[k] for k in ('name','background_patterns','pack_bytes','animation')} for r in stress],
        limits='SPI totals include one room pack (128 sprite tiles), its baked BG animation, and one music stream. Exclude HUD, dynamically loaded boss/follower/effect graphics, game state, and cache/transfer workspace. These are not sprite blit timing or peak OAM measurements.')
    (OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
    # A single 8.3 SD filename avoids Petit FatFs long-name/root-entry limits.
    # Sorted 12-byte directory entries can be searched without loading them all.
    ordered=sorted(manifest['rooms'],key=lambda r:(r['group'],r['room'],r['map_id'],r['side_view']))
    physics=(ROOT/'default/world/PHYSICS.BIN').read_bytes()
    physics_offset=32+len(ordered)*12
    position=physics_offset+len(physics)
    directory=bytearray(); blobs=[]
    for row in ordered:
        blob=(OUT/'packs'/f'{row["name"]}.RPK').read_bytes()
        directory.extend(struct.pack('<4BII',row['group'],row['room'],row['map_id'],int(row['side_view'])*2,position,len(blob)))
        blobs.append(blob); position+=len(blob)
    header=struct.pack('<4sHHIIIII4x',b'RMX2',2,12,len(ordered),32,physics_offset+768,position,physics_offset)
    container=header+directory+physics+b''.join(blobs)
    assert len(container)==position
    (OUT/'ROOMS.DAT').write_bytes(container)
    reread=(OUT/'ROOMS.DAT').read_bytes()
    for i,row in enumerate(ordered):
        group,room,map_id,side,offset,size=struct.unpack_from('<4BII',reread,32+i*12)
        assert (group,room,map_id,side)==(row['group'],row['room'],row['map_id'],int(row['side_view'])*2)
        assert hashlib.sha256(reread[offset:offset+size]).hexdigest()==row['sha256']
    report['sd_container_bytes']=len(container)
    report['sd_container_sha256']=hashlib.sha256(container).hexdigest()
    (OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
    (OUT/'index.html').write_text('<!doctype html><meta charset="utf-8"><title>DX room compiler</title>'
        '<style>body{font:16px system-ui;background:#181818;color:#eee;margin:2rem}a{color:#8dd7ff}'
        'td,th{padding:.4rem;text-align:right}td:first-child{text-align:left}img{image-rendering:pixelated;max-width:100%}</style>'
        '<h1>DX room compiler</h1><p>Initial room backgrounds, authored entities and warps, initial sprite sheets, and baked background animations.</p>'
        '<p>'+html.escape(report['limits'])+'</p><p><a href="manifest.json">Bindings and unresolved cases</a> · '
        '<a href="validation.json">Memory budgets and validation</a> · <a href="ROOMS.DAT">SD container</a> · <a href="overworld.png">Overworld atlas</a></p>'
        '<img src="samples.png" alt="Representative room backgrounds">'
        '<h2>Indoor areas</h2><p>'+ ' · '.join(f'<a href="area_{g}_{m:02X}.png">{g}:{m:02X}</a>' for g,m in sorted(area) if g) +
        '</p><h2>Room packs</h2><table><tr><th>Group / room / map / side-view</th><th>BG patterns</th><th>Placed entities</th><th>Pack bytes</th><th>Music</th><th>SPI bytes</th><th>Files</th></tr>'+
        ''.join(index_rows)+'</table>',encoding='utf-8')
    print(json.dumps({k:v for k,v in report.items() if k not in ('areas','largest_backgrounds')},indent=2))


if __name__=='__main__': inspect()
