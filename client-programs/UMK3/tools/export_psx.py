"""Install PS1 fighter pixels into the MK1 renderer's existing graphics bank."""
import hashlib
import json
from pathlib import Path
import struct
import numpy as np
from PIL import Image
from psx_assets import Disc, Fighter
from source_projectiles import verify_transfer as verify_projectile_transfer,initial as shot_initial,first_advance as shot_first,preflight as shot_preflight,RATES,VELOCITIES

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT/'build/actors'
ROSTER = [('KANO', 'Kano', 1), ('SUBZERO', 'Sub-Zero', 2), ('SONYA', 'Sonya', 3), ('LKANG', 'Liu Kang', 5), ('ROBO1', 'Sektor', 6), ('ROBO2', 'Cyrax', 4), ('SWAT', 'Stryker', 7), ('ROBO3', 'Smoke', 8)]

# Inherited art the compositor still reads: fifteen banners, two blood sprays.
# Fifteen inherited 1536-byte banners, plus a sixteenth for STRYKER WINS.
PROTECTED = ((1611412, 1635988), (2370508, 2379724))



def wins_banner(blob):
    """Spell CYRAX WINS and SEKTOR WINS over RAIDEN and SCORPION with letters of the other banners.

    Every 128x24 text banner centres 8-pixel letter cells from one font.
    """
    def banner(n):
        a=np.frombuffer(bytes(blob[PROTECTED[0][0]+n*1536:PROTECTED[0][0]+(n+1)*1536]),np.uint8)
        return np.stack([a>>4,a&15],1).reshape(24,128)
    def letters(n,text):
        x=64-len(text)*4
        return {c:banner(n)[:,x+k*8:x+k*8+8] for k,c in enumerate(text)}
    font={**letters(6,'FLAWLESS VICTORY'),**letters(9,'KANO WINS'),**letters(10,'SUB-ZERO WINS')}
    # No banner has an X: cross two of K's diagonal strokes, with K's
    # fill and right/bottom shadow colours and its top and bottom rows.
    k=font['K'];fill,shade=k[7,0],k[7,2];x=np.zeros((24,8),np.uint8)
    rows=['.a....a.','aaf..aaf','aaf..aaf','.aafaaf.','.aafaaf.','..aaaf..','..aaaf..',
          '..aaaf..','.aafaaf.','.aafaaf.','aaf..aaf','aaf..aaf','.ff...ff']
    for r,row in enumerate(rows):x[6+r]=[fill if c=='a' else shade if c=='f' else 0 for c in row]
    assert (k[:6]==0).all() and (k[19:]==0).all();font['X']=x
    # Winner cues are 9+fighter: Cyrax (4) takes RAIDEN, Sektor (6) SCORPION,
    # and Stryker (7) the banner after the fifteen inherited ones.
    for n,text in ((12,'CYRAX WINS'),(14,'SEKTOR WINS'),(15,'STRYKER WINS')):
        out=np.zeros((24,128),np.uint8);left=64-len(text)*4
        for j,c in enumerate(text):out[:,left+j*8:left+j*8+8]=font[c]
        blob[PROTECTED[0][0]+n*1536:PROTECTED[0][0]+(n+1)*1536]=pack(out)


# MK3.EXE's per-fighter blood palette table (MKBLOOD.C ochar_blood_palettes):
# entries 7 and 8 (the two cyborgs) and 14 (Smoke) point at OIL_P, the rest
# at BLOOD_P except Sheeva's.
# MK3.EXE's table of the fighters' own palettes (ochar order, Kano .. Liu
# Kang, then Smoke at 14); entries 7 and 8 are the palettes Sektor's and
# Cyrax's pictures name, and Smoke's pictures name Sektor's.
CHARACTER_PALETTES = 0x80095e48
SMOKE_PALETTE = 0x80013ca4
BLOOD_PALETTES = 0x8009428c
BLOOD_P, OIL_P = 0x80010a70, 0x80010a90


def oil_color(exe):
    """The oil spray's brightest shade as a Uzebox DAC byte, as the port's
    red spray is the brightest red."""
    table = struct.unpack_from('<15I', exe, BLOOD_PALETTES-0x80010000+2048)
    assert [t == OIL_P for t in table] == [i in (7, 8, 14) for i in range(15)] and table[0] == BLOOD_P, table
    words = struct.unpack_from('<16H', exe, OIL_P-0x80010000+2048)
    rgb = max(((c & 31)*255//31, ((c >> 5) & 31)*255//31, ((c >> 10) & 31)*255//31) for c in words[1:1+words[0]])
    level = lambda v, n: min(range(n), key=lambda k: abs(k*255//(n-1)-v))
    return level(rgb[0], 8) | level(rgb[1], 8) << 3 | level(rgb[2], 4) << 6


def oil_ink_for(chosen, oil):
    """The palette slot the oil spray uses: of slots 1-14 (0 is the blood red,
    15 black), the one whose tint points most nearly the way MK3's teal oil
    does. The nearest colour by distance is a pale grey-blue that reads as
    neither oil nor blood; the tint picks the dark grey-green."""
    def tint(c):
        rgb = np.array(((c & 7)*255//7, ((c >> 3) & 7)*255//7, (c >> 6)*85), float)
        return rgb-rgb.mean()
    want = tint(oil)
    return max(range(1, 15), key=lambda k: tint(chosen[k]) @ want/(np.linalg.norm(tint(chosen[k]))+1e-9))


def pack(a):
    return ((a[:, ::2] << 4) | a[:, 1::2]).astype(np.uint8).tobytes()


def main():
    disc = Disc(next((ROOT/'assets/ps1-data').glob('*Track 01*.bin')))
    exe = disc.get('MK3.EXE')
    (OUT/'projectile-transfer.json').write_text(json.dumps(verify_projectile_transfer(exe),indent=2)+'\n')
    from source_movement import export as export_movement
    export_movement(OUT, exe)
    original = (ROOT.parent/'MortalKombat/build/actors/MK.DAT').read_bytes()
    blob = bytearray(original)
    table = struct.unpack_from('<15I', exe, CHARACTER_PALETTES-0x80010000+2048)
    assert table[7] == 0x80013840 and table[8] == 0x800139cc and table[14] == SMOKE_PALETTE
    own_palette = {'ROBO3': SMOKE_PALETTE}
    sources = [Fighter(disc.get(f'{name}/{name}.BIN'), exe, own_palette.get(name)) for name, _, _ in ROSTER]
    from source_sonya_bike import verify as verify_bike,intro as bike_intro,miss as bike_miss,capture as bike_capture,blocked as bike_blocked
    (OUT/'sonya-bike-primitives.json').write_text(json.dumps(dict(
        verify_bike(exe),runtime_enabled=True,
        intro=[bike_intro(sources[2],face) for face in (False,True)],
        miss=[bike_miss(sources[2],fraction) for fraction in (0,65535)],
        blocked=[bike_blocked(sources[2],age,fraction) for age in (7,18) for fraction in (0,65535)],
        capture=[dict(victim=slot,trace=bike_capture(sources[2],victim,age,fraction,54321,
            owner_first=first)) for victim,slot in zip(sources,(1,2,3,5,6,4,7,8))
            for age in (7,18) for fraction in (0,65535) for first in (False,True)]),indent=2)+'\n')
    from bike_assets import programs as bike_programs,export as export_bike
    bike=bike_programs(sources)
    from source_legs import programs as leg_programs,export as export_legs
    legs=leg_programs(sources)
    from source_zoom import programs as zoom_programs
    zoom=zoom_programs(sources)
    from source_liu_bike import programs as liu_bike_programs,export as export_liu_bike
    liu_bike=liu_bike_programs(sources)
    from source_air_cast import programs as air_cast_programs,export as export_air_cast
    air_cast=air_cast_programs(sources[3])
    from source_sky_ice import actor as sky_actor,verify as sky_verify
    sky=dict(sky_verify(exe),actor_fields=sky_actor(sources[1]))
    from source_run import script as run_script,RUN_RATES
    run_scripts=[run_script(f) for f in sources]
    from source_combat import recover as recover_combat
    combat = recover_combat(exe, sources)
    from source_combos import recover as recover_combos
    combos=recover_combos(exe,sources)
    from source_punches import recover as recover_punches
    punches=recover_punches(exe,sources)
    from source_casts import recover as recover_casts
    casts=recover_casts(exe,sources)
    from source_extended import recover as recover_extended
    extended = recover_extended(exe)
    from source_reactions import verify as verify_reactions,recipes,KEEP_POSE
    from source_geometry import multipart_bounds,strike_geometry
    hit_callbacks,block_callbacks=verify_reactions(exe)
    from source_collapse import verify as verify_collapse,recipe as collapse_recipe
    collapse_source=verify_collapse(exe)
    reactions=[recipes(f) for f in sources]
    for i,f in enumerate(sources):reactions[i][110:112]=[collapse_recipe(f,i),collapse_recipe(f,i)]
    from source_reactions import SPEAR_TUG,SPEAR_DIZZY
    from source_actions import verify as verify_actions,recipes as action_recipes,KEEP as ACTION_KEEP
    action_report=verify_actions(exe)
    from source_throws import recipes as throw_recipes,verify as verify_throws,KEEP as THROW_KEEP
    throw_report=verify_throws(exe)
    throws=[[throw_recipes(a,v,i) for v in sources] for i,a in enumerate(sources)]
    actions=[action_recipes(f,slot) for f,(_,_,slot) in zip(sources,ROSTER)]
    from source_stationary import recover as recover_stationary
    swipe=recover_stationary(exe,sources[0])
    samples = []
    for fighter in sources[:4]: # The shared palette predates Sektor; keep the others' pixels.
        for animation in (0, 11, 14, 17, 20):
            for frame in fighter.animation(animation):
                a = np.asarray(fighter.image(frame))
                samples.append(a[:, :, :3][a[:, :, 3] != 0])
    # Balance fighter skin/costumes with the actual arenas. Skin-only training
    # made neutral masonry/shadows collapse to olive and yellow-brown tones.
    from psx_backgrounds import Arena,STAGES
    fighter_pixels=np.concatenate(samples)
    arena_pixels=np.concatenate([np.asarray(Arena(disc,exe,i).image().crop((96,0,416,240)).convert('RGB'))[::4,::4].reshape(-1,3) for i in range(len(STAGES))])
    repeat=(len(fighter_pixels)+len(arena_pixels)-1)//len(arena_pixels)
    pixels=np.concatenate((fighter_pixels,np.tile(arena_pixels,(repeat,1))[:len(fighter_pixels)])).reshape(1,-1,3)
    learned = Image.fromarray(pixels).quantize(colors=12, dither=Image.Dither.NONE)
    rgb = np.array(learned.getpalette()[:36]).reshape(12, 3).astype(int)
    dac = ((rgb[:, 0]*7+127)//255 | ((rgb[:, 1]*7+127)//255) << 3 | ((rgb[:, 2]*3+127)//255) << 6)
    # Reserve costume blue/green before filling with learned skin/shadow tones.
    # Distinct RGB colors can collapse onto one DAC value, so deduplicate here.
    chosen = [7, 255, 191, 216, 32, 173, 82, 4, 91, 164]
    for color in list(dac)+[72, 101, 92, 4, 2, 64, 84, 81]:
        # Dark olive is a poor shared substitute for the arenas' neutral gray.
        if color and int(color)!=9 and int(color) not in chosen and len(chosen) < 15:
            chosen.append(int(color))
    assert len(chosen) == 15
    # Cyrax, Sektor and Smoke bleed oil: their spray borrows the palette colour
    # nearest MK3's oil shade, so the shared palette keeps all its art colours.
    oil_ink = oil_ink_for(chosen, oil_color(exe))
    palette = np.array(chosen+[0])
    blob[:16] = palette.astype(np.uint8).tobytes()
    colors = np.stack(((palette & 7)*255//7, ((palette >> 3) & 7)*255//7, (palette >> 6)*85), axis=-1)
    # What each slot stands for in the fighters' art: the stages' palettes
    # keep their tuned slots near these means (export_psx_world.py).
    slot_sum, slot_count = np.zeros((16, 3)), np.zeros(16)
    def quantize(im,track=True):
        a = np.asarray(im.convert('RGBA'))
        # Index zero is transparency; the inherited arena/HUD palette stays fixed.
        delta = a[:, :, None, :3].astype(np.int32)-colors[None, None, 1:, :]
        result = (np.sum(delta*delta, axis=-1).argmin(axis=-1)+1).astype(np.uint8)
        result[a[:, :, 3] == 0] = 0
        shown = a[:, :, 3] != 0
        if track:
            np.add.at(slot_sum, result[shown], a[:, :, :3][shown])
            slot_count[:] += np.bincount(result[shown], minlength=16)
        return result
    start = cursor = 30976
    table, previews, provenance = [], [], []
    animation_directories=[]
    victory_durations=[]
    victories=[]
    shots, normal_tables, hurt_tables, reaction_tables, reaction_report = [], [], [], [], []
    action_tables,air_tables=[],[]
    throw_maps=[]
    combo_tables=[]
    combo_flash=[]
    punch_tables=[]
    cast_tables=[]
    allocations=[]
    ice_pages=set()
    def allocate(payload):
        nonlocal cursor
        for first,last in PROTECTED:
            if cursor<last and cursor+len(payload)>first:cursor=last
        if cursor+len(payload)>len(blob):blob.extend(bytes(cursor+len(payload)-len(blob)))
        address=cursor;blob[cursor:cursor+len(payload)]=payload;cursor+=len(payload)
        allocations.append((address,cursor))
        return address
    def shot_record(fighter,projectile,shot_palette,slot,rate,velocity,track_palette=True,**extra):
        images, origins, native_bounds = [], [], []
        for frame in projectile:
            im = fighter.image(frame, shot_palette)
            l,t,r,b=im.getbbox()
            origins.append((l-256+extra.get('origin_dx',0),t-256))
            native_bounds.append(list(multipart_bounds(fighter,frame)))
            im = im.crop(im.getbbox())
            im = im.resize((max(2, round(im.width/2)), max(1, round(im.height/1.5))), Image.Resampling.NEAREST)
            images.append(im)
        pictures=[];root_values=[]
        for im,(left,up),bounds in zip(images,origins,native_bounds):
            width=(im.width+1)&~1;height=im.height
            canvas=Image.new('RGBA',(width,height));canvas.paste(im,(0,0));a=quantize(canvas,track_palette)
            address=allocate(pack(a));origin=(left,up*2//3)
            root_values.append(origin)
            pictures.append(dict(offset=address,width=width,height=height,origin=origin,bound_left=bounds[0]))
        roots=allocate(b''.join(struct.pack('<IBBhbh',p['offset'],p['width'],p['height'],*p['origin'],p['bound_left']) for p in pictures))
        width=max(p['width'] for p in pictures);height=max(p['height'] for p in pictures)
        address=pictures[0]['offset']
        return dict(offset=address,width=width,height=height,frames=len(images),roots=roots,
            root_values=root_values,pictures=pictures,engine_slot=slot,raw_bounds=native_bounds,
            initial=projectile[0],animation_rate=rate,velocity=velocity,raw_frames=projectile,
            palette_sha256=hashlib.sha256(struct.pack('<%dH'%len(shot_palette),*shot_palette)).hexdigest(),stored_orientations=1,**extra)
    for (filename, name, slot), fighter, normal_set, reaction_set,action_set in zip(ROSTER, sources, combat,reactions,actions):
        data = disc.get(f'{filename}/{filename}.BIN')
        unique, descriptors, animations, clipped = {}, [], [], []
        # MKANI callback7 selects sbENG before the first ring-cast image;
        # callback5 restores the normal fighter palette at field12.
        energized=set(fighter.animation(36)[:4]) if slot==3 else set()
        energized_palette=fighter.frame_palette(fighter.animation(36)[0]) if energized else None
        for animation in range(48+len(normal_set['normals'])+(slot==1)):
            if animation < 40:
                raw = 62 if animation == 39 else (26, 67, 68, 68, 68, 65, 67, 68)[len(table)] if animation == 38 else 0 if animation == 35 else animation
                frames = fighter.animation(raw)
                if animation==13:
                    from source_victory import recipe as victory_recipe
                    frames,durations=victory_recipe(fighter,slot)
                if animation == 38 and slot == 1:
                    frames = frames[1:]
            elif animation<52:
                normal = normal_set['normals'][animation-40]
                frames = [event[0] for events in [normal['startup'],*normal['retract']] for event in events]
            elif animation==52:
                frames=list(dict.fromkeys(p for r in reaction_set if r for p,_,_ in r['stream'] if p!=KEEP_POSE))
                frames=list(dict.fromkeys(frames+fighter.animation(32,part=1)))
            elif animation==53:
                frames=list(dict.fromkeys(p for r in action_set['programs'] for p,_,_,_ in r['stream'] if p!=ACTION_KEEP))
                if slot==3:frames=list(dict.fromkeys(frames+bike['poses']))
                if slot==3:frames=list(dict.fromkeys(frames+legs['poses']))
                if slot==7:frames=list(dict.fromkeys(frames+zoom['poses']))
                if slot==5:frames=list(dict.fromkeys(frames+liu_bike['poses']+air_cast['poses']))
            elif animation==54:
                frames=list(dict.fromkeys(r[0] for t in throws[len(table)] for r in t['stream']))
            elif animation==55:
                frames=list(dict.fromkeys(r[2] for row in throws for r in row[len(table)]['stream'] if r[2]!=THROW_KEEP))
                frames=list(dict.fromkeys(frames+[r[0] for r in legs['targets'][len(table)]['stream']]))
                frames=list(dict.fromkeys(frames+[r[0] for r in zoom['targets'][len(table)]['stream'] if r[0]!=0xfff]))
            elif animation==56:
                frames=list(dict.fromkeys(p for n in combos['fighters'][len(table)]['nodes'] for stream in n['streams'] for p,_,_ in stream))
            elif animation==57:
                frames=list(dict.fromkeys(p for n in punches['fighters'][len(table)]['programs'] for p in n['poses']))
            elif animation==58:
                frames=list(dict.fromkeys(casts['fighters'][len(table)]['poses']))
                if slot==5:frames=list(dict.fromkeys(frames+casts['liu_low']['poses']))
                if slot==2:frames=list(dict.fromkeys(frames+sky['actor_fields']))
            elif slot==1 and animation==59:
                frames=list(dict.fromkeys(swipe['poses']))
            else:
                frames=fighter.animation(53)+fighter.animation(53,part=1)
                if slot==1:frames+=fighter.animation(65)
                if animation==59+(slot==1):
                    frames+=fighter.animation(57)
                    if slot==4:frames+=fighter.animation(71)+fighter.animation(71,part=1)
            sequence = []
            for frame in frames:
                if frame not in unique:
                    im = fighter.image(frame,energized_palette if frame in energized else None)
                    l, t, r, b = im.getbbox()
                    root_y = 114-fighter.ground/1.5
                    assert 0 <= 48+(l-256)/2 and 48+(r-256)/2 <= 112
                    assert animation>=40 or 2 <= root_y+(t-256)/1.5 and root_y+(b-256)/1.5 <= 124
                    # All poses retain their source animation origin, including falls.
                    canvas = im.transform((112, 128), Image.Transform.AFFINE,
                        (2, 0, 256-48*2, 0, 1.5, 256-(114-fighter.ground/1.5)*1.5),
                        Image.Resampling.NEAREST)
                    if animation>=40 and canvas.getbbox()[3]>124:
                        # A few native sweep retractions extend below the
                        # inherited compositor's last actor row.
                        clipped.append(str(frame) if isinstance(frame,tuple) else hex(frame))
                        canvas.paste((0,0,0,0),(0,124,112,128))
                    if frame in energized:
                        # Retain the established fighter/arena slot statistics.
                        # This actor-only palette callback must not retrain stage colors.
                        normal_canvas=fighter.image(frame).transform((112,128),Image.Transform.AFFINE,
                            (2,0,160,0,1.5,256-(114-fighter.ground/1.5)*1.5),Image.Resampling.NEAREST)
                        quantize(normal_canvas)
                    indices = quantize(canvas,track=frame not in energized)
                    occupied = np.argwhere(indices)
                    if not len(occupied):
                        raise ValueError(f'Empty pose: {name}/{animation}')
                    top, left = occupied.min(axis=0)
                    bottom, right = occupied.max(axis=0)+1
                    left = int(left) & ~1
                    right = (int(right)+1) & ~1
                    top, bottom = int(top), int(bottom)
                    if top < 2 or bottom > 124:
                        raise ValueError(f'Pose exceeds renderer rows: {name}/{animation}')
                    a = indices[top:bottom, left:right]
                    height, width = a.shape
                    assert width//2*height<=4096, 'Frozen picture exceeds its reserved SPI cache slot'
                    # One orientation: the renderer mirrors a flipped fighter while drawing.
                    pixels = pack(a)
                    bounds = bytearray()
                    # Width and row endpoints are even. The opposite face's
                    # exact bounds are (width-right,width-left); keep one copy.
                    for row in a:
                        used = np.flatnonzero(row)
                        bounds.extend((int(used[0]) & ~1, (int(used[-1])+2) & ~1) if len(used) else (0, 0))
                    payload = pixels+bytes(bounds)
                    # A two-byte page identity avoids another native image
                    # lookup in the frozen-pixel cache. Pad only collisions,
                    # including any future smaller actor pictures.
                    if cursor>>8 in ice_pages:cursor=(cursor+255)&~255
                    address=allocate(payload)
                    assert address>>8 and address>>8 not in ice_pages
                    ice_pages.add(address>>8)
                    # The renderer's exact clipped-rectangle stamp does not
                    # need a separate source-row cursor when a bitmap cannot
                    # be clipped at both the top and bottom simultaneously.
                    assert height<=124, 'Bitmap is too tall for the framebuffer identity cache'
                    descriptor = struct.pack('<IBbBb', address, width, left-24, height, top-38)
                    descriptors.append(descriptor)
                    unique[frame] = len(descriptors)-1
                sequence.append(unique[frame])
            animations.append(sequence)
        throw_maps.append(unique)
        directory = allocate(b''.join(descriptors))
        entries = []
        for sequence in animations[:40]:
            entries.append((allocate(b''.join(struct.pack('<H', i) for i in sequence)), len(sequence)))
        run=run_scripts[len(table)]
        run['raw_frames']=run['frames'];run['frames']=[unique[p] for p in run['raw_frames']]
        run['engine_slot']=slot;run['rate']=RUN_RATES[len(table)]
        assert run['frames']==animations[39]
        table.append((directory, entries))
        animation_directories.append(allocate(b''.join(struct.pack('<IB',*entry) for entry in entries)))
        victory_durations.append(allocate(bytes(durations)))
        victories.append(dict(engine_slot=slot,frames=animations[13],ticks=durations))
        # A held arm slave is a separate object, not part of his hurt box.
        native_bounds=[multipart_bounds(fighter,frame[0] if isinstance(frame,tuple) else frame) for frame in unique]
        hurt_tables.append(allocate(b''.join(struct.pack('<4h',*b) for b in native_bounds)))
        reaction_rules=[];reaction_cache={}
        for reaction in reaction_set:
            if reaction is None:
                reaction_rules.append((0,0,0,0,255));continue
            stream=[(KEEP_POSE if p==KEEP_POSE else unique[p],dx,h) for p,dx,h in reaction['stream']]
            payload=b''.join(struct.pack('<Hii',event[0] if write else KEEP_POSE,*motion) for event,motion,write in zip(stream,reaction['motion'],reaction['writes']))
            if payload not in reaction_cache:
                reaction_cache[payload]=allocate(payload)
            from source_reactions import descent_age
            reaction['descent_age']=descent_age(reaction)
            reaction_rules.append((reaction_cache[payload],len(stream),reaction['landing'],reaction['getup'],reaction['descent_age']))
            reaction['stream']=stream
        from source_reaction_policy import record as reaction_record
        reaction_tables.append(allocate(b''.join(reaction_record(*r,kind=n//2) for n,r in enumerate(reaction_rules))))
        reaction_report.append(dict(engine_slot=slot,ground=fighter.ground,frames=list(unique),bounds=native_bounds,
            hurt_directory=hurt_tables[-1],reaction_directory=reaction_tables[-1],animations=animations[:40],reactions=reaction_set))
        normal_rules,normal_cache = [],{}
        for kind, normal in enumerate(normal_set['normals']):
            offsets, lengths, streams = [], [], []
            for outcome in range(3):
                stream, pending = [], 0
                def expand(events):
                    nonlocal pending
                    for frame, ticks, dx, flipped in events:
                        pending += dx
                        for tick in range(ticks):
                            stream.append((unique[frame] | (flipped << 15), pending if tick == 0 else 0))
                            pending = 0
                expand(normal['startup'])
                startup = len(stream)
                frame, _, _, flipped = normal['startup'][-1]
                # Punch collision also checks after each of five sleeps;
                # the last check and the first retract picture share a tick.
                hold = normal['active']-(kind<2) if outcome==0 or kind<2 else 0
                hold += normal['holds'][outcome]
                expand([(frame,hold,0,flipped)])
                expand(normal['retract'][outcome])
                assert pending == 0 and len(stream)<256
                assert all(-128<=dx<=127 for _,dx in stream)
                payload = b''.join(struct.pack('<Hb',*event) for event in stream)
                if payload not in normal_cache:
                    normal_cache[payload]=allocate(payload)
                offsets.append(normal_cache[payload]); lengths.append(len(stream)); streams.append(stream)
            normal['startup_ticks'] = startup
            normal['active_end'] = startup+normal['active']-1
            normal['lengths'] = lengths
            normal['streams'] = streams
            from source_quick_audio import voice_base
            normal['voice_base']=voice_base(slot,kind)
            normal_rules.append((offsets,lengths,startup,normal['active_end'],normal['voice_base'],normal['damage'],normal['chip']))
        normal_tables.append(normal_rules)
        punch_slots=[bytes(36) for _ in range(12)]
        for program in punches['fighters'][len(punch_tables)]['programs']:
            program['frames']=[unique[p] for p in program['poses']]
            frames=program['frames']
            punch_slots[program['state']]=struct.pack('<18H',*(frames+[frames[-1]]*(18-len(frames))))
        punch_tables.append(allocate(b''.join(punch_slots)))
        cast=casts['fighters'][len(cast_tables)]
        cast['frames']=[unique[p] for p in cast['poses']]
        cast_tables.append((allocate(struct.pack('<%dH'%len(cast['frames']),*cast['frames'])),cast['length'],cast['release']))
        if slot==4:
            # UMK3 bomb3: eight opening sleeps, successful sitting duck22,
            # then eight closing sleeps. The runtime skips four hold fields
            # when the producer takes the native18-field dud branch.
            poses=cast['poses'];assert len(poses)==43
            from source_bomb import HOLD as bomb_hold
            bomb_cast=[unique[p] for p in poses[:8]+[poses[7]]*bomb_hold+poses[-8:]]
            bomb_cast=(allocate(struct.pack('<%dH'%len(bomb_cast),*bomb_cast)),len(bomb_cast),8)
        if slot==5:
            low=casts['liu_low'];low['frames']=[unique[p] for p in low['poses']]
            low['offset']=allocate(struct.pack('<%dH'%len(low['frames']),*low['frames']))
        action_rules=[];action_cache={}
        if slot==1:
            kano_roll=[unique[p] for p in fighter.animation(26)[1:]]
            kano_roll_address=allocate(struct.pack('<%dH'%len(kano_roll),*kano_roll))
        for program in action_set['programs']:
            stream=[(ACTION_KEEP if p==ACTION_KEEP else unique[p],dx,y,flags) for p,dx,y,flags in program['stream']]
            assert all(p==ACTION_KEEP or p<0x800 for p,_,_,_ in stream)
            collision=[ACTION_KEEP if p==ACTION_KEEP else unique[p] for p in program['collision_poses']]
            encoded=stream
            if 'phase_ring' in program:
                program['phase_ring']=[unique[p] for p in program['phase_ring']]
                # Bit11 is unused by this roster's bitmap IDs. Recoil records
                # refer to a cursor-relative native roll picture instead.
                encoded=[(p if phase is None else 0x800|phase,dx,y,flags) for (p,dx,y,flags),phase in zip(stream,program['phase_indices'])]
                collision=[p if phase is None else 0x800|phase for p,phase in zip(collision,program['phase_indices'])]
            payload=b''.join(struct.pack('<HihHhHH',p|(flags<<12),velocity,y,fraction,post//65536,post&65535,hit_pose|(0x8000 if vertical else 0))
                for (p,dx,y,flags),fraction,velocity,post,hit_pose,vertical in zip(encoded,program['fractions'],program['velocities'],program['post_y'],collision,program['vertical_velocity']))
            if payload not in action_cache:
                action_cache[payload]=allocate(payload)
            action_rules.append((action_cache[payload],len(stream),program['landing'],program['flags'],program['animation']))
            program['stream']=stream
            program['collision_poses']=[ACTION_KEEP if p==ACTION_KEEP else unique[p] for p in program['collision_poses']]
        rule_directory=allocate(b''.join(struct.pack('<IBBBB',*r) for r in action_rules))
        action_tables.append((rule_directory,action_set['hit'],action_set['block'],*action_set['air']))
        air_rules=[]
        for air in action_set['air_data']:
            frames=[unique[p] for p in air['poses']+air['retract']]
            air_rules.append((allocate(struct.pack('<'+'H'*len(frames),*frames)),len(air['poses']),air['start'],air['checks'],air['animation']))
            air['poses']=frames[:len(air['poses'])];air['retract']=frames[len(air['poses']):]
        air_tables.append(air_rules)
        action_set['engine_slot']=slot
        combo_rules=[]
        for node in combos['fighters'][len(table)-1]['nodes']:
            offsets=[]
            for stream in node['streams']:
                payload=b''.join(struct.pack('<Hb',unique[p]|(flip<<15),dx) for p,dx,flip in stream)
                offsets.append(allocate(payload))
            node['offsets']=offsets
            node['poses']=[[unique[p]|(flip<<15) for p,dx,flip in s] for s in node['streams']]
            combo_rules.append((*offsets,*node['lengths'],node['start'],node['next'],node['alternate'],node['time'],node['button'],node['requirement'],node['strike'],node['attack']>>8))
        combo_tables.append(sum(map(len,combo_flash)))
        combo_flash.append(combo_rules)
        # Flight images use their own palettes, rather than the fighter palette.
        if slot == 6:
            # Eight point_rocket parts of two pictures; part 3 flies level.
            from source_combat import part_start
            starts=[part_start(fighter,55,part) for part in range(8)]
            projectile=[fighter.u32(a+4*n) for a in starts for n in range(2)]
            assert min(projectile)>15 and all(fighter.u32(a+8)==1 for a in starts)
            assert projectile[6:8]==[0x2324,0x2338]
            shot_palette=fighter.frame_palette(0x2324)
        else:
            if slot == 8:
                # MK3 Smoke spear: get_char_ani(ANIM_TABLE2, 12), rate 4.
                projectile = fighter.animation(77);initial = projectile[0]
                shot_palette = fighter.frame_palette(initial)
            elif slot == 7:
                # swat_bomb_proc: find_ani2_part2(ANIM_SWAT_BOMB), rate 4.
                projectile = fighter.animation(65, 1);initial = projectile[0]
                shot_palette = fighter.frame_palette(initial)
            elif slot == 4:
                # MKZAP net_proc: ANIM_ROBO_NET from robo_open_chest's release.
                projectile = fighter.animation(66);initial = projectile[0];projectile = projectile[1:]
                shot_palette = fighter.frame_palette(initial)
            elif slot == 2:
                initial = fighter.animation(36, 1)[-3]
                projectile = fighter.animation(36, 1)[-2:]
                shot_palette = fighter.frame_palette(fighter.animation(36, channel='slave')[0])
            else:
                initial = fighter.animation(55)[-1] if slot==1 else fighter.animation(36,1,channel='slave')[-1] if slot==5 else fighter.animation(36,channel='slave')[0]
                projectile = fighter.animation(55, 1 if slot == 1 else 0)
                palette_frame = fighter.animation(36, channel='slave')[0] if slot in (3, 5) else fighter.animation(55)[0]
                shot_palette = fighter.frame_palette(palette_frame)
            projectile=[initial]+projectile
        # Shot kind 4 is Sub-Zero's sky ice; kinds 7..13 are the impacts, so
        # Cyrax's net takes kind 14, Stryker's grenade 16 and Smoke's spear 17.
        shots.append(shot_record(fighter,projectile,shot_palette,14 if slot==4 else 16 if slot==7 else 17 if slot==8 else slot,RATES[len(shots)],VELOCITIES[len(shots)],
            initial_offset=shot_initial(slot),first_advance_offset=shot_first(slot),
            # The spear forms with adjust_xy(-230,34): its rope trails back
            # through Smoke, and the renderer clips it at his chest.
            **(dict(origin_dx=-230) if slot==8 else {})))
        im = fighter.image(fighter.animation(0)[0])
        im = im.crop(im.getbbox())
        previews.append(im)
        assert len(descriptors)<=512, 'Native bitmap IDs overlap framebuffer identity flags'
        provenance.append(dict(name=name, engine_slot=slot, disc_file=f'{filename}/{filename}.BIN',
            sha256=hashlib.sha256(data).hexdigest(), native_frames=len(descriptors),
            animations=[len(s) for s in animations[:40]], directory=directory,bounds_orientations=1,
            clipped_sweep_retract_frames=clipped))
    from source_forming import program as forming_program
    sky_matches=forming_program(sources[1],'sky')['match_fields']
    sky_frames=allocate(b''.join(struct.pack('<H',throw_maps[1][p]|(0x8000 if age in sky_matches else 0)) for age,p in enumerate(sky['actor_fields'])))
    shots.append(shot_record(sources[1],sources[1].animation(65,3),sources[1].frame_palette(0x2280),4,3,0,
        vertical=True,source='MKZAP sky_ice_proc'))
    # Impact art plays after the collision object is gone. Engine slot 6+fighter.
    # Kano ANIM_PROJECTILE part 3 and Sonya part 2 follow looping flight parts.
    def impact(fighter,frames,palette,slot,source):
        shots.append(shot_record(fighter,frames,fighter.frame_palette(palette),slot,4,0,impact=True,source=source))
    def script_after(fighter,first):
        start=next(p for p in range(fighter.u32(55*4),fighter.u32(55*4)+256,4) if fighter.u32(p)==first);result=[]
        while fighter.u32(start):result.append(fighter.u32(start));start+=4
        return result
    impact(sources[0],script_after(sources[0],0x206c),sources[0].animation(55)[0],7,'MKZAP kano_zap_proc: find_ani_part_a14(ANIM_PROJECTILE,3), mframew(4)')
    impact(sources[1],sources[1].animation(36,2),sources[1].animation(36,channel='slave')[0],8,'MKZAP sz_zap_hit: find_ani_part_a14(ANIM_ZAP,3), mframew(4)')
    impact(sources[2],script_after(sources[2],0x20e0),sources[2].animation(36,channel='slave')[0],9,'MKZAP sonya_zap_proc: find_ani_part2(ANIM_PROJECTILE), mframew(4)')
    # Liu Kang's dragon ends in MKFX lineup_explode, a_dave_explode. Its heap is
    # in MK3.EXE itself, in the same script/frame/descriptor format as fighters.
    class ExplodeHeap(Fighter):
        def __init__(self,executable):
            self.data=executable[0x9396c:0x9396c+0x8000];self.executable=executable
            self.load_address,=struct.unpack_from('<I',executable,0x18);self.palette=()
    blast=ExplodeHeap(exe);blast_frames=[blast.u32(p) for p in range(0x20,0x40,4)]
    assert blast.u32(0)==8 and blast_frames==[0xa8,0xc0,0xd4,0xe8,0xfc,0x110,0x124,0x138] and not blast.u32(0x40)
    impact(blast,blast_frames,blast_frames[0],11,'MKFX lineup_explode: a_dave_explode, mframew(4)')
    assert [q['frames'] for q in shots[-4:]]==[6,10,7,8]
    # Both of Sektor's rockets end in the same explosion, at their own root.
    shots.append(dict(shots[-1],engine_slot=12,source='MKZAP rocket_explode_fx: a_dave_explode, mframew(4)'))
    shots.append(dict(shots[-1],engine_slot=13,source='MKZAP swat_bomb_proc: make_lineup_explode, a_dave_explode, mframew(4)'))
    # Cyrax's bomb (shot kind 15) turns at rate 3; robo_bomb_explode's
    # ANIM_GROUND_EXP plays as his impact (6+4), 4 fields a picture.
    cyrax=sources[5];bomb_frames=cyrax.animation(69);assert len(bomb_frames)==10
    shots.append(shot_record(cyrax,[bomb_frames[0]]+bomb_frames,cyrax.frame_palette(bomb_frames[0]),15,3,0,source='MKZAP rbomb4: ANIM_ROBO_BOMB, init_anirate(3)'))
    blast_frames=cyrax.animation(87);assert len(blast_frames)==9
    impact(cyrax,blast_frames,blast_frames[0],10,'MKFX robo_bomb_explode: ANIM_GROUND_EXP (table 2, 22), mframew(4)')
    from source_bomb import verify as verify_bomb,export as export_bomb
    bomb=dict(export_bomb(OUT,cyrax,allocate),instructions=verify_bomb(exe))
    (OUT/'bomb.json').write_text(json.dumps(bomb,indent=2)+'\n')
    from source_grenade import verify as verify_grenade,export as export_grenade
    grenade=dict(export_grenade(OUT,sources[6],allocate,bomb['thresholds']+bomb['path_count']*2),instructions=verify_grenade(exe))
    (OUT/'grenade.json').write_text(json.dumps(grenade,indent=2)+'\n')
    from source_combo_message import export as export_combo_message
    combo_message=export_combo_message(OUT,disc,exe,allocate,pack)
    from psx_backgrounds import Arena
    sky_arenas=[Arena(disc,exe,i) for i in range(11)]
    sky_initial=[a.ceiling-a.ground+3-367 for a in sky_arenas]
    assert all(y>>8==-3 for y in sky_initial)
    (OUT/'psx_sky_assets.h').write_text('#pragma once\n#define PSX_SKY_FRAMES %dUL\nstatic const u8 psx_sky_initial_low[11] PROGMEM={%s};\n'%(sky_frames,','.join(str(y&255) for y in sky_initial)))
    (OUT/'sky-ice.json').write_text(json.dumps(dict(sky,runtime_enabled=True,frames_offset=sky_frames,slave_match_bit=0x8000,slave_match_fields=sky_matches,initial_y=sky_initial,projectile=next(q for q in shots if q['engine_slot']==4)),indent=2)+'\n')
    ch=['/* MKCOMBO graphs from the supplied executable. Field streams are SPI data. */','#pragma once',
        'typedef struct __attribute__((packed)){u32 frames[3];u8 length[3],start,next,alternate,time,button,requirement,strike,animation;} PsxComboNode;',
        'static const u8 psx_combo_starts['+str(len(sources))+'] PROGMEM={'+','.join(map(str,combo_tables))+'};',
        'static const u8 psx_combo_roots['+str(len(sources))+'][2] PROGMEM={'+','.join('{%d,%d}'%tuple(a['roots']) for a in combos['fighters'])+'};']
    combo_rule_address=allocate(b''.join(struct.pack('<3I11B',*r) for rules in combo_flash for r in rules))
    ch.append(f'#define PSX_COMBO_TABLE {combo_rule_address}UL')
    (OUT/'psx_combo_assets.h').write_text('\n'.join(ch)+'\n')
    combos['executable_sha256']=hashlib.sha256(exe).hexdigest()
    (OUT/'combos.json').write_text(json.dumps(combos,indent=2)+'\n')
    throw_tables=[]
    for i,row in enumerate(throws):
        rules=[]
        for j,t in enumerate(row):
            stream=[(throw_maps[i][ap]|(af<<15),(THROW_KEEP if vp==THROW_KEEP else throw_maps[j][vp])|(vf<<15),x,y,fl) for ap,af,vp,vf,x,y,fl in t['stream']]
            # Object-facing changes are commands, not absolute values to
            # reapply after an independent victim process changes its flip.
            prior=1
            for n,r in enumerate(stream[:t['release']]):
                if r[-1]&16:
                    flip=r[1]>>15
                    if flip!=prior:stream[n]=(*r[:-1],r[-1]|128)
                    prior=flip
            payload=b''.join(struct.pack('<HHihHB',r[0],r[1],motion[0],r[3],motion[1],r[4]) for r,motion in zip(stream,t['motion']))
            address=allocate(payload)
            rules.append((address,t['flight'][0]&0xffffffff,t['owner_end'],t['land'],t['getup'],t['victim_end'],t.get('owner_flags',0),t['damage'],t['release']))
            t['stream']=stream
        throw_tables.append(rules)
    export_bike(OUT,bike,sources,throw_maps,allocate)
    leg_rules,zoom_rules=export_legs(OUT,legs,sources,throw_maps,allocate,zoom)
    export_liu_bike(OUT,liu_bike,sources,throw_maps,allocate)
    air_cast_frames=export_air_cast(OUT,air_cast,sources[3],throw_maps[3],allocate)
    from source_clone import export as export_clone
    export_clone(OUT,sources[1],throw_maps[1],allocate)
    from source_object_flags import verify as verify_object_flags
    (OUT/'native-object-flags.json').write_text(json.dumps(verify_object_flags(exe),indent=2)+'\n')
    from source_air_slam import export as export_air_slam
    export_air_slam(OUT,sources,throw_maps,allocate)
    throw_rules=allocate(b''.join(struct.pack('<II7B',*r) for rules in throw_tables for r in rules))
    th=['/* MKSLAM paired animations and native victim motion in SPI RAM. */','#pragma once',
        'typedef struct __attribute__((packed)){u32 offset,velocity;u8 owner_end,land,getup,victim_end,owner_flags,damage,release;} PsxThrow;',
        f'#define PSX_THROW_TABLE {throw_rules}UL',
        '#define PSX_CYRAX_BODY 4','#define PSX_WASTED_RELEASE 16']
    from source_cyrax_body import verify as verify_cyrax_body
    (OUT/'cyrax-body.json').write_text(json.dumps(verify_cyrax_body(exe),indent=2)+'\n')
    (OUT/'psx_throw_assets.h').write_text('\n'.join(th)+'\n')
    throw_report.update(fighters=throws,executable_sha256=hashlib.sha256(exe).hexdigest())
    (OUT/'throws.json').write_text(json.dumps(throw_report,indent=2)+'\n')
    # Old image pixels and disabled throw/pose directories are reclaimed.
    # Live ending/mechanics tables stay below 30976; banners start at 1611412.
    # Keep using MK's movement programs, but store their records in the same
    # resident SPI bank as its ending programs rather than scarce AVR flash.
    import ast,re
    movement_header=OUT/'movement_assets.h'
    text=movement_header.read_text()
    match=re.search(r'static const MkMovementStep mk_movement_steps\[\] PROGMEM=(.*?);',text)
    records=ast.literal_eval(match[1].replace('{','[').replace('}',']'))
    movement_address=allocate(b''.join(struct.pack('<HBB',*r) for r in records))
    movement_header.write_text(text[:match.start()]+f'#define MK_MOVEMENT_TABLE {movement_address}UL'+text[match.end():])
    # Retain the inherited animation programs verbatim in the same SPI bank.
    for filename,name,width in [('assets.h','mk_sequences',1),('assets.h','mk_walk_sequences',1),('combat_assets.h','mk_hit_sequence',2),('audio_assets.h','mk_pause_rows',1)]:
        path=OUT/filename;text=path.read_text()
        from source_legacy import array_payload
        match,payload=array_payload(text,name,width==2)
        if name=='mk_pause_rows':
            ids_match,ids=array_payload(text,'mk_pause_row_ids',False)
            assert len(ids)==64 and len(payload)==24*16
            payload=b''.join(payload[i*16:(i+1)*16] for i in ids)
            text=text[:ids_match.start()]+text[ids_match.end():]
            match,_=array_payload(text,name,False)
        address=allocate(payload)
        path.write_text(text[:match.start()]+f'#define {name.upper()} {address}UL'+text[match.end():])
    # The original contiguous banners share an exact1536-byte stride. Retain
    # their bytes and derive addresses instead of storing15 identical offsets.
    seq=OUT/'sequence_assets.h';text=seq.read_text()
    match,payload=array_payload(text,'mk_banner_offsets',False)
    offsets=struct.unpack('<15I',payload)
    assert list(offsets)==[offsets[0]+i*1536 for i in range(15)]
    seq.write_text(text[:match.start()]+f'#define MK_BANNER_BASE {offsets[0]}UL'+text[match.end():])
    # Combat rules share the already resident bank. The compositor row's
    # unused tail is the transient SRAM view, so this costs no persistent RAM.
    normal_table_address=allocate(b''.join(struct.pack('<3I8B',*offsets,*lengths,*rest)
        for rules in normal_tables for offsets,lengths,*rest in rules))
    for slot,rules in enumerate(normal_tables):
        for kind,(offsets,lengths,*rest) in enumerate(rules):
            combat[slot]['normals'][kind]['rule_address']=normal_table_address+(slot*12+kind)*20
            combat[slot]['normals'][kind]['offsets']=offsets
    swipe['frames']=[throw_maps[0][p] for p in swipe['poses']]
    swipe['collision_frame']=throw_maps[0][swipe['collision_pose']]
    swipe['offset']=allocate(b''.join(struct.pack('<Hb',p,0) for p in swipe['frames']))
    swipe['rule_address']=allocate(struct.pack('<3I8B',*[swipe['offset']]*3,*[46]*3,6,6,255,26,3))
    swipe['strike_address']=allocate(struct.pack('<hhb5B',*strike_geometry(swipe['box'],1,53,1)))
    swipe['executable_sha256']=hashlib.sha256(exe).hexdigest()
    (OUT/'swipe.json').write_text(json.dumps(swipe,indent=2)+'\n')
    from source_ground import export as export_ground
    ground_directories=export_ground(OUT,sources,(0,4,1,13,7,8,5,14),throw_maps,allocate)['directories']
    air_common=[r[1:] for r in air_tables[0]]
    assert air_common==[(3,7,15,24),(3,7,16,23),(3,7,16,24),(3,7,15,25)]
    for rules in air_tables:
        assert [r[1:] for r in rules]==air_common
        assert [r[0]-rules[0][0] for r in rules]==[0,10,20,30]
    action_report['air_common']=dict(count=3,start=7,end=[15,16,16,15],animation=[24,23,24,25],frame_bases=[r[0][0] for r in air_tables],runtime_flash_bytes=16)
    strike_records=[n for f in extended['fighters'] for n in f['strikes']]+combos['strikes']
    combo_start=len(extended['fighters'])*6
    assert len(strike_records)==combo_start+7
    sx,sy,sw,sh,reaction,damage,flags=sky['strike_raw']
    strike_records.append(dict(name='sky-ice',box=[sx,sy,sw,sh],flags=flags,port_reaction=255,block_reaction=reaction&255,damage=damage>>8,chip=damage&255))
    extended_strike_address=allocate(b''.join(struct.pack('<hhb7B',*strike_geometry(n['box'],n['flags'],n.get('port_reaction',n.get('reaction')),n.get('port_block',n['block_reaction'])),n['damage'],n['chip']) for n in strike_records))
    from source_combat import check_executable,STRIKE_TABLES
    base=check_executable(exe)
    def word(a):return struct.unpack_from('<I',exe,a-base+2048)[0]
    bike_box=struct.unpack_from('<hhhhHHH',exe,word(word(STRIKE_TABLES+4)+20*4)-base+2048)
    assert bike_box==(54,3,57,53,0x0d01,0x1603,1),bike_box
    bike_strike=allocate(struct.pack('<hhb7B',*strike_geometry(bike_box[:4],1,13,1),22,3))
    preflight=shot_preflight(exe)
    preflight_address=allocate(b''.join(struct.pack('<hhb5B',*n['geometry']) for n in preflight))
    assert cursor < 3100000, ('Native bank exceeds residency budget',cursor)
    # Banners and blood are still read by the inherited compositor.
    for first,last in PROTECTED:assert blob[first:last]==original[first:last]
    wins_banner(blob)
    normal_strike_address=allocate(b''.join(struct.pack('<hhb5B',*strike_geometry(n['box'],n['flags'],n['reaction'],n['block_reaction']))
        for f in combat for n in f['normals']))
    from source_moves import recover as recover_commands,runtime_programs
    commands=recover_commands(exe)
    command_programs,command_data=runtime_programs(commands)
    command_address=allocate(command_data)
    # Each fighter's SPI table addresses, eight per fighter, in the bank
    # rather than seven flash tables (PSX_OWN_* below names the columns).
    own_columns=[[d for d,_ in table],animation_directories,victory_durations,punch_tables,hurt_tables,reaction_tables,[r[0][0] for r in air_tables]]
    # Columns 8..14 are his MKPROP set: program table, hit and block
    # programs, and the four air programs (PsxPropSet's old fields).
    # Column 15: the kind-14 rule directory of its one owner, Sonya's leg
    # grab or Stryker's baton toss (PSX_OWN_PAIRED).
    paired_rules={2:leg_rules,6:zoom_rules}  # blocks: strike, targets, rules
    own_address=allocate(b''.join(struct.pack('<16I',*(c[n] for c in own_columns),ground_directories[n],*action_tables[n],paired_rules.get(n,0)) for n in range(len(sources))))
    from source_movement import flight
    jump_address=allocate(b''.join(struct.pack('<i',y) for y in flight()))
    # Cast programs: each fighter's own, then sky ice, Liu's air and low
    # fireballs and Cyrax's bomb (PsxCastIndex). Two bytes pad the last
    # record so PsxCastField may read four.
    low=casts['liu_low']
    assert len(cast_tables)==len(sources)==8
    cast_records=cast_tables+[(sky_frames,48,21),(air_cast_frames,255,20),(low['offset'],low['length'],low['release']),bomb_cast]
    from forming_assets import export as export_forming,shot_phases,FIELDS as FORMING_FIELDS
    forming_roots=export_forming(OUT,sources,cast_records,shots,shot_record,allocate)
    cast_address=allocate(b''.join(struct.pack('<IBB',address|((18+i)<<24) if forming_roots[i] else address,length,release)
                                  for i,(address,length,release) in enumerate(cast_records))+bytes(2))
    shot_roots_address=allocate(struct.pack('<30I',*[next((q['roots'] for q in shots if q['engine_slot']==i),0) for i in range(18)],*forming_roots))
    phase_data,packed_shots=shot_phases(shots);shot_phases_address=allocate(phase_data)
    cast_check_address=allocate(bytes(v&255 for r in casts['prechecks'] for v in r['box']))
    reaction_gravity=[]
    for kind in range(62):
        values={r['reactions'][kind*2+short]['flight'][2] if r['reactions'][kind*2+short] and r['reactions'][kind*2+short]['flight'] else 0 for r in reaction_report for short in (0,1)}
        assert len(values)==1,(kind,values)
        gravity=values.pop();assert 0<=gravity<65536
        reaction_gravity.append(gravity)
    gravity_address=allocate(struct.pack('<62H',*reaction_gravity))
    from source_run import audio as run_audio,fields as run_fields,RUN_FIELDS,FOOTSTEP_BASE
    run_sounds=run_audio()
    run_rows=[run_fields(r,rate,group) for r,rate,group in zip(run_scripts,RUN_RATES,run_sounds['groups'])]
    assert all(0<=pose<0x8000 for rows in run_rows for pose,_ in rows)
    run_address=allocate(b''.join(struct.pack('<H',pose|(0x8000 if sound==FOOTSTEP_BASE else 0)) for rows in run_rows for pose,sound in rows))
    from hud_bar_assets import export as export_hud_bars
    export_hud_bars(OUT,allocate)
    from timer_bits import export as export_timer_bits
    export_timer_bits(OUT,allocate)
    from source_jump import export as export_jump_poses,FIELDS as JUMP_POSE_FIELDS
    jump_poses_address=export_jump_poses(OUT,exe,sources,throw_maps,allocate)
    from source_freeze_blast import recover as recover_freeze_blast
    freeze=recover_freeze_blast(exe,sources[1])
    freeze['art']=shot_record(sources[1],freeze['raw_frames'],sources[1].frame_palette(freeze['raw_frames'][0]),255,3,0,track_palette=False)
    freeze['center_storage']='existing native hurt-box tables'
    pictures=freeze['art']['pictures']
    freeze['expanded_frame_bytes']=9
    freeze['expanded_frames']=allocate(b''.join(struct.pack('<IBBhb',p['offset'],p['width'],p['height'],*p['origin']) for p in pictures for _ in range(freeze['hold_fields'])))
    low=min((((q+p['origin'][0])>>1)&~1)-((q>>1)&~1) for p in pictures for q in range(4))
    high=max((((q+p['origin'][0])>>1)&~1)-((q>>1)&~1)+p['width'] for p in pictures for q in range(4))
    top=min(p['origin'][1] for p in pictures);bottom=max(p['origin'][1]+p['height'] for p in pictures)
    freeze['screen_bounds']=[low,high,top,bottom]
    (OUT/'freeze-blast.json').write_text(json.dumps(freeze,indent=2)+'\n')
    (OUT/'psx_freeze_assets.h').write_text('#pragma once\n#define PSX_FREEZE_BLAST_FRAMES %dUL\n#define PSX_FREEZE_BLAST_FIELDS %d\n'%(freeze['expanded_frames'],freeze['lifetime_fields']))
    assets=OUT/'assets.h'
    assets.write_text(re.sub(r'(#define MK_ASSET_BYTES )\d+UL',r'\g<1>'+str(len(blob))+'UL',assets.read_text()))
    (OUT/'MK.DAT').write_bytes(blob)
    header = ['/* Generated from supplied PS1 disc. SPI tables, not flash image data. */', '#pragma once',
        'typedef struct __attribute__((packed)){u32 offset;u8 count;} PsxAnimation;',
        f'#define PSX_OWN_TABLE {own_address}UL',f'#define PSX_JUMP_TABLE {jump_address}UL',
        f'#define PSX_RUN_TABLE {run_address}UL',f'#define PSX_RUN_FIELDS {RUN_FIELDS}',
        f'#define PSX_JUMP_POSES {jump_poses_address}UL',f'#define PSX_JUMP_POSE_FIELDS {JUMP_POSE_FIELDS}',
        '#define psx_directories 0','#define psx_animation_directories 1','#define psx_victory_ticks 2',
        '#define psx_punch_directories 3','#define psx_hurt_directories 4','#define psx_reaction_directories 5','#define psx_air_frames 6',
        '#define PSX_OWN_PAIRED 15']
    sonya_run=run_scripts[2]
    assert [r["loop_start"] for r in run_scripts]==[0,0,2,0,0,0,0,0],[r['loop_start'] for r in run_scripts]
    header += [f'#define MK_OIL_INK {oil_ink}',f'#define PSX_SPEAR_TUG {SPEAR_TUG}',f'#define PSX_SPEAR_DIZZY {SPEAR_DIZZY}',
        # Once his victim is in, Smoke's chest closes (its last six fields).
        f'#define PSX_SPEAR_CLOSE {casts["fighters"][7]["length"]-6}']
    header += [f'#define PSX_SONYA_RUN_FIRST_PASS {len(sonya_run["frames"])}',f'#define PSX_SONYA_RUN_LOOP_FRAMES {len(sonya_run["frames"])-sonya_run["loop_start"]}']
    (OUT/'run.json').write_text(json.dumps(dict(source=['MKJOY.C WALKWAKE/JOY_RUN/run_setup/reduce_turbo_bar','MKINIT.C update_bar_common after process_dispatch','MKANI.C init_anirate/next_anirate and ANIM_RUN commands from supplied disc','MKSOUND.C group_sound(7)/gs_run/ochar_voice_groups/rsnd_footstep'],executable_sha256=hashlib.sha256(exe).hexdigest(),fighters=run_scripts,audio=run_sounds,table=dict(offset=run_address,fields=RUN_FIELDS,record_bytes=2,footstep_bit=32768),limitations='Four footstep samples selected using the port clock; footsteps yield when both SFX lanes are occupied. Two effect lanes replace PS1 polyphony; other process/velocity persistence still requires audit.'),indent=2)+'\n')
    (OUT/'psx_assets.h').write_text('\n'.join(header)+'\n')
    (OUT/'fighter_slots.json').write_text(json.dumps(dict(sum=slot_sum.tolist(),count=slot_count.tolist())))
    (OUT/'victory.json').write_text(json.dumps(dict(source='MKCANNED.C:victory_animation/mframew',fighters=victories),indent=2)+'\n')
    cast_header=['/* MKZAP caster frame programs; frames live in the embedded SPI bank. */','#pragma once',
        f'#define PSX_CAST_TABLE {cast_address}UL',f'#define PSX_FORMING_FIELDS {FORMING_FIELDS}']
    cast_header.append('#define PSX_KANO_ZAP_STAMP '+str(casts['fighters'][0]['umk3_zap_timestamp_field'])+'u')
    cast_header.append(f'#define PSX_CAST_CHECKS {cast_check_address}UL')
    (OUT/'psx_cast_assets.h').write_text('\n'.join(cast_header)+'\n')
    casts['executable_sha256']=hashlib.sha256(exe).hexdigest()
    (OUT/'casts.json').write_text(json.dumps(casts,indent=2)+'\n')
    normal_header = ['/* Native STRKTBL process rules in the resident embedded bank. */','#pragma once',
        'typedef struct __attribute__((packed)){u32 offset[3];u8 length[3],start,end,voice,damage,chip;} PsxNormal;',
        f'#define PSX_NORMAL_TABLE {normal_table_address}UL',
        f'#define PSX_KANO_SWIPE_RULE {swipe["rule_address"]}UL',
        f'#define PSX_KANO_SWIPE_COLLISION_POSE {swipe["collision_frame"]}']
    (OUT/'psx_normal_assets.h').write_text('\n'.join(normal_header)+'\n')
    punches['executable_sha256']=hashlib.sha256(exe).hexdigest()
    (OUT/'punches.json').write_text(json.dumps(punches,indent=2)+'\n')
    geometry=['/* MKANI multipart bounds and source-scaled STRKTBL records. */','#pragma once',
        'typedef struct __attribute__((packed)){s16 left[2];s8 top;u8 width,height,flags,hit,block;} PsxStrike;',
        '#define PSX_SUBZERO_GROUND '+str(sources[1].ground),
        'static const u8 psx_ground['+str(len(sources))+'] PROGMEM={'+','.join(str(f.ground) for f in sources)+'};',
        f'#define PSX_NORMAL_STRIKES {normal_strike_address}UL',
        f'#define PSX_KANO_SWIPE_STRIKE {swipe["strike_address"]}UL']
    geometry += ['typedef struct __attribute__((packed)){PsxStrike box;u8 damage,chip;} PsxExtendedStrike;',
        f'#define PSX_EXTENDED_STRIKES {extended_strike_address}UL',f'#define PSX_PREFLIGHT_STRIKES {preflight_address}UL',f'#define PSX_BIKE_STRIKE {bike_strike}UL',
        f'#define PSX_COMBO_STRIKE_BASE {combo_start}',f'#define PSX_SKY_STRIKE {len(strike_records)-1}',
        '#define PSX_FREEZE_FIELDS %d'%extended['freeze_ticks']]
    extended['strike_storage']=dict(offset=extended_strike_address,records=len(strike_records),record_bytes=12,combo_start=combo_start,preflight=preflight_address,runtime_scratch=60)
    geometry.append(f'#define PSX_REACTION_GRAVITY {gravity_address}UL')
    (OUT/'psx_collision_assets.h').write_text('\n'.join(geometry)+'\n')
    teleport_above=actions[4]['programs'][1]['above']
    action_header=['/* Native MKPROP paths and MKSTAT air_strike. SPI field programs. */','#pragma once',
        '#define PSX_OWN_PROPS 8']
    assert all(len(r)==7 for r in action_tables)
    action_header+=['/* All16 native rules share these fields; export assertions verify every record. */','#define PSX_AIR_COUNT 3','#define PSX_AIR_START 7',f'#define PSX_KANO_ROLL_TABLE {kano_roll_address}UL',f'#define PSX_KANO_ROLL_COUNT {len(kano_roll)}',
        # Sektor leaves his fall a body below the floor, and crosses the line
        # above his opponent on this field of either rise.
        f'#define PSX_TELEPORT_DEPTH {sources[4].ground}',f'#define PSX_TELEPORT_ABOVE {teleport_above}',
        # Smoke's stat_do_inviso is one more program of his own set.
        f'#define PSX_INVISO_PROGRAM {actions[7]["inviso"]}']
    assert actions[7]['programs'][1]['above']==teleport_above and sources[7].ground==sources[4].ground
    (OUT/'psx_action_assets.h').write_text('\n'.join(action_header)+'\n')
    action_report.update(fighters=actions,executable_sha256=hashlib.sha256(exe).hexdigest(),
        source=['MKPROP.C:prop_kano_cannon_ball/kroll_hit/prop_do_slide/slide_is_over',
                'MKPROP.C:prop_do_sonya_square_wave/prop_do_super_kang/super_kick_land',
                'MKSTAT.C:air_strike/next_anirate/mid_air_pause/jump_up_land_jsrp'],
        limitations='Native base jumps and velocities are in movement.json; body repell, corner callbacks, CPU graph choices and fractional reaction/controlled-flight/throw motion run in the reused engine. Native signed stage extents/camera and X integration are implemented; other process ordering remains unfinished.')
    (OUT/'actions.json').write_text(json.dumps(action_report,indent=2)+'\n')
    extended.update(executable_sha256=hashlib.sha256(exe).hexdigest(),full_strength=166,
        source=['MKSTAT.C:do_jumpup_kick_punch/do_flip_*','MKPROP.C:prop_do_*',
                'MKZAP.C:projectile_flight','MKREACT.C:r_*/zap_stumble/r_freeze'],
        limitations='Core air/rush animation, movement and recovery steps are in actions.json. Base jumps and native stage/camera space are implemented. Direct Ken transfers retain special eligibility separately from takeover locks; corner takeover/terminal exits and human block-loop returns follow the source. Defensive AI is adapted.')
    (OUT/'extended.json').write_text(json.dumps(extended,indent=2)+'\n')
    (OUT/'collapse.json').write_text(json.dumps(dict(source=collapse_source,fighters=[dict(engine_slot=r['engine_slot'],record=r['reactions'][110]) for r in reaction_report]),indent=2)+'\n')
    (OUT/'reactions.json').write_text(json.dumps(dict(executable_sha256=hashlib.sha256(exe).hexdigest(),
        hit_table='0x80096b88',block_table='0x80096d20',hit_callbacks=list(map(hex,hit_callbacks)),
        block_callbacks=list(map(hex,block_callbacks)),fighters=reaction_report,
        internal_aliases={'10':{'function':'r_airpunch','address':'0x8006104c'},
                          '13':{'function':'generic_airborn_hit','address':'0x80061a4c'}},
        source=['MKANI.C:highest/lowest/leftmost/rightmost_mpart','MKJOY.C:strike_check/cbox_squeeze',
                'MKREACT.C:r_*/block_shake/gup2','MKOBJ.C:gravity_n_bounds/display_object_lists'],
        limitations='Native body repell, fractional motion and signed stage/camera space are implemented. Corner takeover/terminal exits and human block-loop returns follow the source; defensive AI is adapted. Stage transitions and fatality reactions are omitted.'),indent=2)+'\n')
    (OUT/'combat.json').write_text(json.dumps(dict(executable_sha256=hashlib.sha256(exe).hexdigest(),
        strike_tables='0x8009a998',full_strength=166,process_rate=60,button_timestamp_rate=55,
        source=['MKJOY.C:JOY_HI_PUNCH/JOY_LO_PUNCH/punch_sleep/striker',
                'MKSTAT.C:stat_do_*/kick2/retract_strike_act',
                'MKCOMBO.C:do_elbow/do_knee with dial-a-combos disabled','MKANI.C:mframew/do_next_a9_frame'],
        fighters=combat,limitations='Native normal collision and victim paths are in reactions.json. Air/rush steps are in actions.json; base jumps are in movement.json. Body repell and signed stage/camera space are native. Corner takeover/terminal exits and human block-loop returns follow the source; additional specials remain unfinished and defensive AI is adapted.'),indent=2)+'\n')
    special = ['/* Generated PS1 flight images; indexed by inherited fighter slot. */', '#pragma once']
    special.append(f'#define PSX_SHOT_ROOTS {shot_roots_address}UL')
    special.append(f'#define PSX_SHOT_PHASES {shot_phases_address}UL')
    special.append('#define PSX_SHOT_ORIENTATIONS 1')
    special.append('static const u8 psx_shot_meta[18] PROGMEM={'+','.join(map(str,packed_shots))+'};')
    special += [f'#define PSX_BOMB_PATH {bomb["path"]}UL',f'#define PSX_BOMB_FIELDS {bomb["fields"]}',
        f'#define PSX_BOMB_THRESHOLDS {bomb["thresholds"]}UL',f'#define PSX_BOMB_PATH_COUNT {bomb["path_count"]}',
        f'#define PSX_BOMB_CLASS_LOOKUP {bomb["class_lookup"]}UL',
        f'#define PSX_BOMB_CLASS_PAGES {bomb["class_pages"]}UL',
        f'#define PSX_BOMB_STRIKES {bomb["strikes"]}',f'#define PSX_BOMB_EXPLOSION_DROP {bomb["explosion_drop"]}',
        f'#define PSX_GRENADE_ROW {(grenade["path"]-bomb["path"])//2}',f'#define PSX_GRENADE_STRIDE {grenade["rows"]}',f'#define PSX_GRENADE_SPEED {grenade["speed"]}L']
    (OUT/'psx_special_assets.h').write_text('\n'.join(special)+'\n')
    from source_moves import recover
    command_header = ['/* Generated from the supplied executable SMOVE/scom records. */', '#pragma once',f'#define PSX_COMMAND_PROGRAMS {command_address}UL']
    (OUT/'command-programs.json').write_text(json.dumps(dict(offset=command_address,row_bytes=13,fighter_stride=78,programs=command_programs),indent=2)+'\n')
    for command in commands:
        ident = 'PSX_'+command['move'].upper().replace('-', '_')
        history = 0
        for direction in command['facing_right']:
            history = (history << 4) | {6:4, 7:2, 8:3, 9:1}[direction]
        legal = sum(port for native, port in [(16,256),(128,1024),(32,1),(64,2048),(8,512),(4,32768)]
            if command['legal_buttons'] & native)
        for name, value in [('HISTORY',history),('MASK',(1<<(len(command['facing_right'])*4))-1),('WINDOW',command['window_ticks']),('LEGAL',legal)]:
            command_header.append(f'#define {ident}_{name} {value}u')
    command_header.append('#define PSX_COMMAND_MAX_WINDOW '+str(max(c['window_ticks'] for c in commands))+'u')
    (OUT/'psx_commands.h').write_text('\n'.join(command_header)+'\n')
    (OUT/'specials.json').write_text(json.dumps(dict(executable_sha256=hashlib.sha256(exe).hexdigest(),
        runtime_programs_reference='command-programs.json',recovered_commands_do_not_imply_runtime_support=True,
        commands=commands, projectiles=[q for q in shots if not q.get('impact')], impacts=[q for q in shots if q.get('impact')],combo_message=combo_message, preflight=preflight,raw_rush_animations=[26,67,68,68,68], raw_run_animation=62,
        run=dict(source_velocity="SCX(0x80000)",native_velocity=0x66666,full_stamina=48,recovery_delay=40,animation_ticks=RUN_RATES),
        button_timestamp_rate=55,process_rate=60,kano_charge_timestamp_ticks=80,
        limitations='Native strike geometry/damage and victim paths are in extended.json/reactions.json; core air/rush movement/recovery is in actions.json; base jumps use movement.json; native normal locks, landing interrupts and getup special transfers are implemented; command windows use the recovered 55 Hz timestamp clock'),indent=2)+'\n')
    # SCX velocity * 1/2 viewport conversion, in inherited Q4 coordinates.
    (OUT/'special_reference.h').write_text('static const u8 mk_native_shot_damage[7] PROGMEM={19,19,0,19,19,19,20};\n'
        'static const u8 mk_native_rush_damage[7] PROGMEM={23,23,10,0,23,0,16};\n'
        '')
    import re
    dynamics = OUT/'dynamics_assets.h'
    dynamics.write_text(re.sub(r'static const u8 mk_special_motion[^;]+;', 'static const u8 mk_special_motion[7][6] PROGMEM={{60,26,8,52,3,27},{51,24,0,64,6,26},{64,24,0,51,8,28},{51,15,0,64,8,34},{45,23,7,68,0,43},{51,28,0,64,8,34},{60,12,7,0,0,32}};', dynamics.read_text()))

    from psx_select import export as export_select
    front,panels,select_report=export_select(disc,exe,previews,OUT,
        (ROOT/'build/reference/umk3/src/MKTEXT.C').read_text())
    from psx_title import export as export_title
    title,title_report=export_title(disc,OUT)
    title_palette=len(front);title_pixels=title_palette+16
    front+=title
    select_previews=len(front);front+=panels
    from runtime_rules import export as export_runtime_rules
    front+=export_runtime_rules(OUT,oil_ink,len(front))
    # LoadPlanGet restores exactly MK_FRONT_BYTES when retaining the resident
    # fighter bank, so menus may temporarily cover more than the old prefix.
    assert len(front)<=len(blob),'Frontend exceeds the resident bank restored after selection'
    (OUT/'FRONT.DAT').write_bytes(front)
    (OUT/'front_assets.h').write_text('#pragma once\n#define MK_FRONT_BYTES %dUL\n#define MK_TITLE_PALETTE %dUL\n#define MK_TITLE_PIXELS %dUL\n#define MK_SELECT_PREVIEWS %dUL\n'%(len(front),title_palette,title_pixels,select_previews))
    (OUT/'title.json').write_text(json.dumps(title_report,indent=2)+'\n')
    sheet = Image.new('RGBA', (100*len(previews), 140))
    for i, im in enumerate(previews):
        sheet.paste(im, (100*i, 0))
    sheet.save(OUT/'ps1-source-fighters.png')
    report = dict(disc_volume=disc.volume, source_repository='https://github.com/RetailGameSourceCode/UltimateMortalKombat3',
        executable_sha256=hashlib.sha256(exe).hexdigest(), fighters=provenance,
        replacement_region=[start, cursor], replacement_bytes=cursor-start,
        protected_regions=[list(r) for r in PROTECTED],
        compression='MKSONY.C types 0/1/2/3', projectiles=shots, scope='Native PS1 artwork, strike geometry, damage and victim reactions; reused movement/contact engine with core PS1 move steps')
    (OUT/'psx.json').write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps(dict(fighters=len(ROSTER), native_frames=sum(f['native_frames'] for f in provenance), bytes=cursor-start)))


if __name__ == '__main__':
    main()
