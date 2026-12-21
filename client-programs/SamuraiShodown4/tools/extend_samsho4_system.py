"""Append ROM system actions to a retained export without recapturing old art."""
import argparse,hashlib,json,os,pickle,struct,shutil
from pathlib import Path
import numpy as np
import build_samsho4 as build
from samsho4_combat import FRAME_BYTES,long,trace
from samsho4_match_assets import memberships,pose_roles
from samsho4_special_commands import DIRECT,DIRECT_ALIASES,RISING,direct_capture_options

# Combination drawings held longer so that the largest matches fit in SPI RAM.
COMBO_HOLDS=dict(kyoshiro=2,gaira=2,amakusa=4)
# Bare-handed drawings held longer, for the same reason.
BARE_HOLDS={}

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--checkpoint',type=Path,required=True)
    parser.add_argument('--baseline',type=Path,default=build.ROOT/'build/samsho4')
    parser.add_argument('--captures',type=Path,default=build.ROOT/'build/arcade-captures')
    parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--mode',choices=('system','recovery','reaction','guard','healing','down','leaping','combo','weapons','specials'),default='system')
    parser.add_argument('--prepare-only',action='store_true')
    parser.add_argument('--fighters-limit',type=int,default=13,help='Prepare a completed capture batch without final packing')
    args=parser.parse_args();out=args.output.resolve();out.mkdir(exist_ok=True,parents=True)
    base=args.captures.resolve();baseline=args.baseline.resolve()
    exp,fighters,_=pickle.loads(args.checkpoint.read_bytes())
    assert not hasattr(exp,{'system':'system_lookup','recovery':'recovery_lookup','reaction':'reaction_repairs','guard':'guard_lookup','healing':'heal_lookup','down':'down_attack_lookup','leaping':'leap_lookup','combo':'combo_lookup','weapons':'weapon_clips','specials':'art_records'}[args.mode]),'Use a checkpoint before the requested extension'
    original_clips=list(exp.clips);original_frames=bytes(exp.frames)
    original_bases=[p[0] for p in exp.profiles]+[len(original_clips)]
    old_counts=list(map(len,fighters));old_starts=[sum(old_counts[:i]) for i in range(13)]
    additions=[];extra_clips=[]
    progress=out/(args.mode+'-extension.progress.pkl')
    if progress.exists():exp,additions,extra_clips=pickle.loads(progress.read_bytes())
    if args.mode in ('recovery','reaction'):
        from samsho4_recovery import mark_retained_down_sides
        report=mark_retained_down_sides(exp,base)
        (out/'retained-down-side-reference.json').write_text(json.dumps(report,indent=2)+'\n')
    for identity,(name,_) in enumerate(build.ROSTER):
        if identity>=args.fighters_limit:break
        if identity<len(additions):
            if args.mode=='combo':
                from samsho4_combos import annotate_normal_cancels
                annotate_normal_cancels(exp,base,identity,name)
            continue
        exp.directory=base/name;exp.movement=base/'movement'/name
        exp.direct_directory=base/'specials'/name;exp.victory_directory=base/'victory'/name
        exp.knockdown_directory=base/'knockdown'/name;exp.final_victory_directory=base/'final-victory'/name
        exp.rising_directories=[base/'rising-reactions'/a/name for a in ('haohmaru','genjuro')]
        start=old_starts[identity];end=start+old_counts[identity]
        exp.pose_ids.clear();exp.field_visuals.clear()
        exp.art_ids={(size,x,y,*(rgba.tobytes() for rgba in colors)):i for i,(size,x,y,colors) in enumerate(exp.art[start:end],start)}
        pointer=long(trace(base/name)[1][0][2],0x4e)
        palettes=[np.fromfile(p,dtype='<u2',count=4096) for p in sorted((base/name).glob(f'1-{pointer:08x}-*.bin'))]
        # All captures use the same stable costume banks. The normal exporter
        # performs the per-frame red-flash and real boss-palette correction.
        exp.palette_source=next(p for p in palettes if np.unique(p[0x801:0x810]).size>4 and np.unique(p[0xa01:0xa10]).size>4)
        first_clip=len(exp.clips);first_art=len(exp.art)
        exp.clip_base=first_clip-(original_bases[identity+1]-original_bases[identity])
        if args.mode=='specials':
            from samsho4_pose_repairs import apply_repairs
            repairs=getattr(exp,'pose_repair_report',None)
            if repairs is None:repairs=exp.pose_repair_report={}
            repairs[name]=apply_repairs(exp,name,identity,original_bases[identity],first_art)
            print('Repaired',name,len(repairs[name]),'drawings',flush=True)
        if args.mode=='system':exp.add_system_actions(base/'system-actions'/name,name)
        elif args.mode=='recovery':
            from samsho4_recovery import add_recoveries,repair_ground_reactions
            add_recoveries(exp,base/'recovery',name)
            repair_ground_reactions(exp,base,name)
        elif args.mode=='weapons':
            from samsho4_weapons import add_weapons
            from samsho4_unarmed import add_unarmed
            add_weapons(exp,build.ROOT/'build/parity-combat-systems',name)
            add_unarmed(exp,build.ROOT/'build/parity-combat-systems',name,identity,base)
        elif args.mode=='specials':
            from samsho4_arts import export_fighter
            export_fighter(exp,name,identity,build.ROOT/'build/special-moves/art'/name)
            from samsho4_collapse import add_collapse
            add_collapse(exp,base,out,name)
            from samsho4_explosion_push import add_blown
            add_blown(exp,base,out,name)
        elif args.mode=='combo':
            from samsho4_combos import add_combos,annotate_normal_cancels
            annotate_normal_cancels(exp,base,identity,name)
            add_combos(exp,build.ROOT/'build/parity-combat-systems',name)
        elif args.mode=='leaping':
            from samsho4_leaping import add_leaping
            add_leaping(exp,base/'leaping'/name,name)
        elif args.mode=='down':
            from samsho4_down_attack import add_down_attack
            add_down_attack(exp,base/'down-attacks'/name,name)
        elif args.mode=='healing':
            from samsho4_healing import add_healing
            add_healing(exp,base/'healing',name)
        elif args.mode=='guard':
            from samsho4_guard_break import add_guard_breaks
            add_guard_breaks(exp,base/'guard-breaks',name)
        else:
            from samsho4_recovery import repair_ground_reactions
            repair_ground_reactions(exp,base,name)
        extra_clips.append(list(range(first_clip,len(exp.clips))))
        additions.append(list(range(first_art,len(exp.art))))
        temporary=progress.with_suffix('.tmp');temporary.write_bytes(pickle.dumps((exp,additions,extra_clips)));temporary.replace(progress)
        print('Extended',name,len(additions[-1]),'new poses',flush=True)
    if args.prepare_only:
        temporary=progress.with_suffix('.tmp');temporary.write_bytes(pickle.dumps((exp,additions,extra_clips)));temporary.replace(progress)
        print('Prepared extension; final packing deferred',flush=True);return
    assert len(additions)==13,'Final packing requires all fighters'
    if args.mode=='specials' and hasattr(exp,'combo_lookup'):
        from samsho4_combos import thin
        for i,(name,_) in enumerate(build.ROSTER):print('Combination drawings',name,thin(exp,i,COMBO_HOLDS.get(name,1)),'bytes',flush=True)
        if hasattr(exp,'unarmed_report'):
            from samsho4_unarmed import thin_bare
            holds=json.loads(os.environ.get('SAMSHO4_BARE_HOLDS','null')) or BARE_HOLDS
            for i,(name,_) in enumerate(build.ROSTER):print('Bare-handed drawings',name,thin_bare(exp,i,name,holds.get(name,1),original_bases[i+1]-original_bases[i]),'bytes',flush=True)
    all_art=exp.art;new_art=[];pose_map={};new_fighters=[]
    for i in range(13):
        ids=list(range(old_starts[i],old_starts[i]+old_counts[i]))+additions[i]
        for old in ids:pose_map[old]=len(new_art);new_art.append(all_art[old])
        new_fighters.append([all_art[n] for n in ids])
    clips=[];frames=bytearray();frame_map={};profiles=[]
    for i,profile in enumerate(exp.profiles):
        profiles.append((len(clips),*profile[1:]))
        for old in [*range(original_bases[i],original_bases[i+1]),*extra_clips[i]]:
            first,count=exp.clips[old];begin=len(frames)//FRAME_BYTES
            for n in range(first,first+count):
                frame_map[n]=len(frames)//FRAME_BYTES
                record=bytearray(exp.frames[n*FRAME_BYTES:(n+1)*FRAME_BYTES])
                struct.pack_into('<H',record,1,pose_map[struct.unpack_from('<H',record,1)[0]])
                if record[5]&32:
                    for pos in (31,36):
                        pose=struct.unpack_from('<H',record,pos)[0]
                        if pose!=65535:struct.pack_into('<H',record,pos,(pose&32768)|pose_map[pose&32767])
                frames.extend(record)
            clips.append((begin,count))
    def remap(value):
        if isinstance(value,dict):
            return {k:[pose_map[p] for p in v] if k in ('poses','getup_poses') else pose_map[v] if k=='final_pose' else frame_map[v] if k=='record_start' else remap(v) for k,v in value.items()}
        if isinstance(value,list):return [remap(v) for v in value]
        return value
    exp.rising_report=remap(exp.rising_report);exp.system_report=remap(exp.system_report)
    if hasattr(exp,'heal_report'):
        exp.heal_report=remap(exp.heal_report)
        exp.heal_fx=[[(pose_map[a] if a!=65535 else a,pose_map[b] if b!=65535 else b,x,y) for a,b,x,y in row] for row in exp.heal_fx]
    if hasattr(exp,'combo_report'):exp.combo_report=remap(exp.combo_report)
    if hasattr(exp,'unarmed_report'):exp.unarmed_report=remap(exp.unarmed_report)
    if hasattr(exp,'weapon_report'):
        exp.weapon_report=remap(exp.weapon_report)
        for fighter in exp.weapon_report.values():
            for path in fighter['paths']:
                for field in path['fields']:field['pose']=(field['pose']&32768)|pose_map[field['pose']&32767]
        paths=[]
        for row in exp.weapon_paths:
            mapped=[]
            for path in row:
                data=bytearray(path)
                for n in range(0,len(data),7):
                    pose=struct.unpack_from('<H',data,n)[0];struct.pack_into('<H',data,n,(pose&32768)|pose_map[pose&32767])
                mapped.append(bytes(data))
            paths.append(mapped)
        exp.weapon_paths=paths
    if hasattr(exp,'art_records'):
        from samsho4_arts import remap_paths
        remap_paths(exp,pose_map);(out/'special-move-reference.json').write_text(json.dumps(exp.art_report,indent=2)+'\n')
    if hasattr(exp,'leap_report'):exp.leap_report=remap(exp.leap_report)
    if hasattr(exp,'down_attack_report'):exp.down_attack_report=remap(exp.down_attack_report)
    if hasattr(exp,'guard_report'):exp.guard_report=remap(exp.guard_report)
    if hasattr(exp,'recovery_report'):exp.recovery_report=remap(exp.recovery_report)
    if hasattr(exp,'reaction_repairs'):exp.reaction_repairs=remap(exp.reaction_repairs)
    for p in baseline.glob('*.json'):
        if 'reference' in p.name or 'modifiers' in p.name:(out/p.name).write_text(json.dumps(remap(json.loads(p.read_text())),indent=2)+'\n')
    exp.frames=frames;exp.clips=clips;exp.art=new_art;exp.profiles=profiles;exp.clip_base=profiles[-1][0]
    if args.mode in ('recovery','reaction'):
        report=mark_retained_down_sides(exp,base)
        assert not any(r['missing_reaction_tail'] for r in report),'Incomplete retained reaction'
        (out/'retained-down-side-reference.json').write_text(json.dumps(report,indent=2)+'\n')
    if hasattr(exp,'collapse_report'):(out/'collapse-reference.json').write_text(json.dumps(exp.collapse_report,indent=2)+'\n')
    if hasattr(exp,'blown_report'):(out/'explosion-push-reference.json').write_text(json.dumps(exp.blown_report,indent=2)+'\n')
    combat=exp.write(out)
    source=json.loads((baseline/'graphics-source.json').read_text())
    flat,_,_,_=pickle.loads(Path(source['flat_cache']).read_bytes())
    palette=np.frombuffer(flat[0],dtype=np.uint8).copy()
    if hasattr(exp,'heal_fx'):palette[15]=56
    # Widen the palette bytes first: palette_rgb's arithmetic overflows in eight bits.
    rgb=build.palette_rgb(palette.astype(np.uint16)).astype(np.int32)
    heal_poses={p for row in getattr(exp,'heal_fx',[]) for a,b,_,_ in row for p in (a,b) if p!=65535}
    meta=json.loads((build.BASE/'assets.json').read_text());records=bytearray();rows=[];banks=[]
    recolor_conflicts=[]
    for i in range(13):
        local=bytearray(flat[2][old_starts[i]*14:(old_starts[i]+old_counts[i])*14])
        bounds=bytearray(flat[3][i]);pixels=[bytearray(b) for b in flat[4][i]];locations={}
        # A drawing that only moved keeps the pixels it already has.
        present={}
        repaired=getattr(exp,'pose_repairs',{})
        for n in range(old_counts[i]):
            (w,h),dx,dy,variants=all_art[old_starts[i]+n];record=bytes(local[n*14:n*14+14])
            if pose_map[old_starts[i]+n] in heal_poses:continue
            if repaired.get(old_starts[i]+n)=='colors':continue
            if repaired.get(old_starts[i]+n)=='offsets':local[n*14+5:n*14+7]=struct.pack('<bb',dx,dy);record=bytes(local[n*14:n*14+14])
            first=present.setdefault((w,h,*(v.tobytes() for v in variants)),record)
            # Earlier exports converted such repeats with other palette choices.
            if first!=record:local[n*14:n*14+3]=first[:3];local[n*14+7]=first[7];local[n*14+12:n*14+14]=first[12:]
        # Earlier exports converted their added drawings with an overflowed
        # palette. Convert every retained drawing again where it is stored.
        converted={}
        for n in range(old_counts[i]):
            old=old_starts[i]+n
            if pose_map[old] in heal_poses or repaired.get(old)=='colors':continue
            (w,h),dx,dy,variants=all_art[old];record=local[n*14:n*14+14]
            if record[7]&16 or len(variants)!=2:continue
            images=[build.nearest(rgba[:,:,:3],rgb[1:15])+1 for rgba in variants]
            for image,rgba in zip(images,variants):image[rgba[:,:,3]==0]=0
            if record[7]&8:images=[image[:,::-1] for image in images]
            address=int.from_bytes(record[:3],'little')-meta['sprite_offset']
            data=[build.packed(image)+build.packed(image[:,::-1]) for image in images]
            if converted.setdefault(address,data)!=data:
                recolor_conflicts.append((i,n));continue
            for costume,stored in enumerate(data):pixels[costume][address:address+len(stored)]=stored
        recolored=[old for old in range(old_starts[i],old_starts[i]+old_counts[i]) if repaired.get(old)=='colors']
        for old in recolored+additions[i]:
            (w,h),dx,dy,variants=all_art[old];images=[]
            slot=(old-old_starts[i])*14 if old in recolored else None
            def put(data):
                if slot is None:local.extend(data)
                else:local[slot:slot+14]=data
            record=present.get((w,h,*(v.tobytes() for v in variants)))
            if record and pose_map[old] not in heal_poses:
                put(record[:5]+struct.pack('<bb',dx,dy)+record[7:]);continue
            for rgba in variants:
                image=build.nearest(rgba[:,:,:3],rgb[1:15])+1;image[rgba[:,:,3]==0]=0
                if pose_map[old] in heal_poses:
                    from samsho4_healing import green_pixels
                    image[green_pixels(rgba)]=15
                images.append(image)
            key=(w,h,*(build.packed(image) for image in images))
            if key not in locations:
                address,row_index=meta['sprite_offset']+len(pixels[0]),len(bounds)//16;locations[key]=(address,row_index,0)
                reverse=(w,h,*(build.packed(image[:,::-1]) for image in images))
                if reverse!=key:locations[reverse]=(address,row_index,8)
                for costume,image in enumerate(images):
                    for facing in (image,image[:,::-1]):
                        pixels[costume].extend(build.packed(facing))
                        if not costume:bounds.extend(build.bounds(facing))
            address,row_index,flip=locations[key]
            put(address.to_bytes(3,'little')+struct.pack('<BBbbBHBBH',w,h,dx,dy,1|flip,0,128,0,row_index))
            if slot is not None:present[(w,h,*(v.tobytes() for v in variants))]=bytes(local[slot:slot+14])
        records.extend(local);rows.append(bounds);banks.append(pixels)
    print('Converted retained drawings again;',len(recolor_conflicts),'share pixels with a drawing of other colours',flush=True)
    flat=(palette.tobytes(),flat[1],records,rows,banks,combat,exp.bank_starts,flat[7])
    counts=list(map(len,new_fighters));active=memberships(exp,counts)
    body=pose_roles(exp)
    runtime=repr((DIRECT,DIRECT_ALIASES,sorted(RISING),[direct_capture_options(n) for n,_ in build.ROSTER])).encode()
    sig=hashlib.sha256(runtime+b''.join((build.ROOT/'tools'/n).read_bytes() for n in ('samsho4_combat.py','samsho4_visuals.py','samsho4_recovery.py','samsho4_guard_break.py','samsho4_healing.py','samsho4_down_attack.py','samsho4_leaping.py','samsho4_combos.py','samsho4_unarmed.py','samsho4_weapons.py','samsho4_arts.py','samsho4_specials.py'))).hexdigest()[:16]
    cache=base/f'fighter-assets-{sig}-flat.pkl';cache.write_bytes(pickle.dumps((flat,active,counts,body)))
    metadata={p.name:p.read_bytes() for p in out.iterdir() if p.name=='samsho4_combat_data.h' or p.suffix=='.json' and any(s in p.name for s in ('reference','modifiers','impact-packing','combat-packing'))}
    cache.with_suffix('.metadata.pkl').write_bytes(pickle.dumps(metadata))
    (out/'fighter-export.checkpoint.pkl').write_bytes(pickle.dumps((exp,new_fighters,[exp.clips[p[0]][0]*FRAME_BYTES for p in profiles])))
    (out/'graphics-source.json').write_text(json.dumps(dict(flat_cache=str(cache)))+'\n')
    # Metadata is measured with the host compiler before these are regenerated.
    for name in ('samsho4_frontend.h','samsho4_combat_offset.h'):
        if not (out/name).exists():shutil.copyfile(baseline/name,out/name)
    print('Preserved original poses and palette; added',sum(map(len,additions)),'poses',flush=True)

if __name__=='__main__':main()
