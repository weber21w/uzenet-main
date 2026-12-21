"""Losslessly share packed sprite rows while retaining preflipped pixel data."""
import struct,os

# Body drawings keep one facing; the compositor mirrors the other at draw time.
MIRROR=os.environ.get('SAMSHO4_MIRROR','1')=='1'
_SWAP=bytes(((b&15)<<4)|(b>>4) for b in range(256))


def mirrored(image,stride,height):
    """The other facing of a packed 4-bit image: each row reversed, nibbles swapped."""
    return b''.join(image[r*stride:(r+1)*stride][::-1].translate(_SWAP) for r in range(height))


def share_rows(graphics,sprite_offset,body_poses):
    palette,stages,old_records,old_bounds,old_banks,combat,starts,effects=graphics
    records=bytearray(old_records);banks=[];bound_banks=[];pose=0;report=[]
    for source,bounds_source in zip(old_banks,old_bounds):
        seed=body_poses.get('seed')
        if seed:
            output=[bytearray(bank) for bank in seed['output']]
            row_locations=seed['rows'].copy();images=seed['images'].copy()
            bounds=bytearray(seed['bounds']);bound_locations=seed['bound_locations'].copy()
            base_anchors=seed['anchors']
        else:
            output=[bytearray(),bytearray()];row_locations={};images={};bounds=bytearray();bound_locations={};base_anchors={}
        anchors={}
        def index_pixels(start,end):
            for position in range(start,end-3):
                key=bytes(output[0][position:position+4]+output[1][position:position+4])
                previous=anchors.get(key)
                if previous is None:anchors[key]=position
                elif isinstance(previous,int):anchors[key]=[previous,position]
                else:previous.append(position)
        def shared_slice(row):
            if row[0]<4:return None
            choices=[]
            for offset in range(0,row[0]-3,4):
                key=row[1][offset:offset+4]+row[2][offset:offset+4]
                positions=[]
                for lookup in (anchors,base_anchors):
                    value=lookup.get(key)
                    if value is not None:positions.append((value,) if isinstance(value,int) else value)
                if not positions:return None
                choices.append((sum(map(len,positions)),offset,positions))
            _,offset,groups=min(choices,key=lambda choice:choice[0])
            for positions in groups:
                for location in positions:
                    position=location-offset
                    if position>=0 and all(bank[position:position+row[0]]==pixels for bank,pixels in zip(output,row[1:])):
                        return position
            return None
        first=pose;flat=indexed=substring_rows=0
        # Graphics records are global, but their pixel addresses use the same
        # bank origin. A fighter ends where the next bank's address resets.
        # The caller supplies the precise per-fighter descriptor counts.
        count=body_poses['counts'][len(banks)]
        # Effect draws use complete rows. Exclude their bitmap keys even when
        # another pose shares those pixels with a clipped fighter body.
        eligible=body_poses.get('trim_poses',set());trim_keys=set();full_keys=set()
        for pi in range(pose,pose+count):
            d=old_records[pi*14:pi*14+14]
            key=(int.from_bytes(d[:3],'little'),d[3],d[4])
            (trim_keys if pi in eligible else full_keys).add(key)
        trim_keys-=full_keys
        trimmed_rows=saved_margins=0
        for _ in range(count):
            entry=pose*14;descriptor=records[entry:entry+14]
            if 'active' in body_poses and pose not in body_poses['active']:
                records[entry:entry+14]=bytes(14);pose+=1;continue
            address=int.from_bytes(descriptor[:3],'little');width,height=descriptor[3:5];stride=width//2
            key=(address,width,height)
            if key not in images:
                origin=address-sprite_offset
                pixels=[bytes(bank[origin:origin+width*height]) for bank in source]
                # One drawing placed at several offsets was flattened once for each.
                content=(width,height,key in trim_keys,*pixels)
                if content in images:images[key]=images[content]
            if key not in images:
                half=height*stride
                single=MIRROR and key in trim_keys and all(image[half:]==mirrored(image[:half],stride,height) for image in pixels)
                rows=[(stride,*(image[r*stride:(r+1)*stride] for image in pixels)) for r in range(height*(1 if single else 2))]
                offsets=[0]*len(rows)
                if key in trim_keys:
                    for r,row in enumerate(rows):
                        occupied=[x for x in range(stride) if any(data[x] for data in row[1:])]
                        left,right=(occupied[0],occupied[-1]+1) if occupied else (0,0)
                        offsets[r]=left;rows[r]=(right-left,*(data[left:right] for data in row[1:]))
                        trimmed_rows+=1;saved_margins+=stride-(right-left)
                # A narrow row can reuse a byte-aligned slice of a wider
                # stored row. The assembly blitter still reads its own stride;
                # require the same offset to match both costume banks.
                for row in dict.fromkeys(rows):
                    if row in row_locations:continue
                    if not row[0]:row_locations[row]=0;continue
                    candidate=shared_slice(row)
                    if candidate is not None:
                        row_locations[row]=candidate;substring_rows+=1
                missing={row for row in rows if row not in row_locations}
                if height*6+sum(row[0] for row in missing)<width*height:
                    for row in rows:
                        if row in row_locations:continue
                        row_locations[row]=len(output[0])
                        for bank,data in zip(output,row[1:]):bank.extend(data)
                        index_pixels(row_locations[row],len(output[0]))
                    destination=len(output[0]);flags=16|(64 if single else 0);indexed+=1
                    for facing in ((0,) if single else (0,1)):
                        table=destination+facing*height*3
                        pointers=b''.join(((row_locations[rows[r]]-offsets[r]-table)&0xffffff).to_bytes(3,'little')
                                          for r in range(facing*height,(facing+1)*height))
                        for bank in output:bank.extend(pointers)
                else:
                    destination=len(output[0]);flags=64 if single else 0;flat+=1
                    for bank,image in zip(output,pixels):bank.extend(image[:half] if single else image)
                    index_pixels(destination,len(output[0]))
                    for r,row in enumerate(rows):row_locations.setdefault(row,destination+r*stride+offsets[r])
                images[key]=images[content]=(destination,flags)
            destination,flags=images[key]
            records[entry:entry+3]=(sprite_offset+destination).to_bytes(3,'little')
            records[entry+7]=(descriptor[7]&~112)|flags
            if pose in body_poses['poses']:
                block=((height+7)//8)*16
                start=struct.unpack_from('<H',descriptor,12)[0]*16
                data=bytes(bounds_source[start:start+block*2])
                if len(data)!=block*2:raise ValueError('Truncated sprite bounds')
                if data not in bound_locations:
                    base=len(bounds)//16;bound_locations[data]=(base,0)
                    reverse=data[block:]+data[:block]
                    if reverse!=data:bound_locations[reverse]=(base,32)
                    bounds.extend(data)
                base,mirror=bound_locations[data];records[entry+7]|=mirror
                struct.pack_into('<H',records,entry+12,base)
            else:struct.pack_into('<H',records,entry+12,0)
            pose+=1
        if body_poses.get('retain_seed'):
            assert not base_anchors
            body_poses['seed_result']=dict(output=output,rows=row_locations,images=images,bounds=bounds,bound_locations=bound_locations,anchors=anchors)
        # Reconstruct every orientation and costume, byte for byte. Bounds
        # are checked independently of the bitmap/pointer representation.
        for pi in range(first,pose):
            if 'active' in body_poses and pi not in body_poses['active']:continue
            old=old_records[pi*14:pi*14+14];new=records[pi*14:pi*14+14]
            width,height=new[3:5];stride=width//2
            old_base=int.from_bytes(old[:3],'little')-sprite_offset
            new_base=int.from_bytes(new[:3],'little')-sprite_offset
            for costume in (0,1):
                for facing in (0,1):
                    single=bool(new[7]&64)
                    if single and facing:continue
                    if new[7]&16:
                        table=new_base+facing*height*3;pixels=bytearray()
                        for row in range(height):
                            relative=int.from_bytes(output[costume][table+row*3:table+row*3+3],'little')
                            address=(table+relative)&0xffffff
                            if (int.from_bytes(old[:3],'little'),width,height) in trim_keys:
                                block=((height+7)//8)*16;base=struct.unpack_from('<H',old,12)[0]*16
                                left,right=bounds_source[base+facing*block+row*2:base+facing*block+row*2+2]
                                left//=2;right//=2
                                reconstructed=bytearray(stride)
                                if right>left:
                                    begin=(address+left)&0xffffff
                                    assert begin+right-left<=len(output[costume])
                                    reconstructed[left:right]=output[costume][begin:begin+right-left]
                                pixels.extend(reconstructed)
                            else:pixels.extend(output[costume][address:address+stride])
                    else:pixels=output[costume][new_base+facing*height*stride:new_base+(facing+1)*height*stride]
                    expected=source[costume][old_base+facing*height*stride:old_base+(facing+1)*height*stride]
                    if pixels!=expected:raise ValueError(f'Row sharing changed sprite pixels: {pi},{costume},{facing}')
                    if single and mirrored(bytes(pixels),stride,height)!=source[costume][old_base+height*stride:old_base+2*height*stride]:
                        raise ValueError(f'Mirrored facing differs: {pi},{costume}')
            if pi in body_poses['poses']:
                block=((height+7)//8)*16
                old_base=struct.unpack_from('<H',old,12)[0]*16
                new_base=struct.unpack_from('<H',new,12)[0]*16
                for facing in (0,1):
                    expected=bounds_source[old_base+facing*block:old_base+(facing+1)*block]
                    face=facing^bool(new[7]&32)
                    if bounds[new_base+face*block:new_base+(face+1)*block]!=expected:
                        raise ValueError(f'Row sharing changed sprite bounds: {pi},{facing}')
        if os.environ.get('SAMSHO4_EXPORT_CHECKPOINT')=='1':
            print('Packed fighter sprites',len(banks),len(output[0]),'bytes',substring_rows,'shared slices',flush=True)
        banks.append(output);bound_banks.append(bounds)
        report.append(dict(passed=True,poses=pose-first,flat=flat,indexed=indexed,before=len(source[0]),after=len(output[0]),bounds=len(bounds),substring_rows=substring_rows,trimmed_rows=trimmed_rows,transparent_margin_bytes=saved_margins))
    assert pose*14==len(records)
    return (palette,stages,records,bound_banks,banks,combat,starts,effects),report
