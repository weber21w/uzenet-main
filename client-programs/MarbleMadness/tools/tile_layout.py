"""Rebank backgrounds losslessly for46 RAM tiles and210 ROM IDs per bank."""
from pathlib import Path
import hashlib,json,re

def generate(root,course,source,config,arrays):
    if course not in(2,3):return source,config+'\n#define DIRECT_VRAM_BYTES 700\n'
    folder=root/f'assets/course-{course}';text=(folder/'tiles_source.S').read_text()
    def codes(s):return bytes(map(int,re.findall(r'direct_pair_lut\+(\d+)',s)))
    # The upper table deliberately shares its suffix with the lower prefix.
    full=codes(text);lower=codes(text.split('direct_background_lower:',1)[1])
    tables=[[s[i:i+32]for i in range(0,len(s),32)]for s in(full,lower)]
    oldcut=int(re.search(r'DIRECT_BANK_CUT (\d+)',config)[1]);world=arrays['direct_world_map'];rows=len(world)//28
    rendered=[[tables[y>=oldcut][tile-39]for tile in world[y*28:(y+1)*28]]for y in range(rows)]
    requirements=[set(r)for r in rendered];patches=[]
    if course==3:
        data=arrays['direct_dynamic_patches'];assert len(data)%42==0
        for i,tile in enumerate(data):
            y=61+(i%42)//6;pattern=tables[y>=oldcut][tile-39];requirements[y].add(pattern);patches.append((i,y,pattern))
    slots=51 if course==3 else 46;limit=256-slots
    candidates=[]
    for cut in range(1,rows):
        up=set().union(*requirements[:cut]);lo=set().union(*requirements[cut:])
        if max(len(up),len(lo))<=limit:candidates.append((abs(cut-oldcut),cut,up,lo))
    assert candidates,('Background requires more than two210-tile banks',course)
    _,cut,up,lo=min(candidates,key=lambda v:(v[0],v[1]));common=sorted(up&lo)
    upper=sorted(up-lo)+common;lower=common+sorted(lo-up);banks=[upper,lower]
    mapping=[{p:i+slots for i,p in enumerate(b)}for b in banks]
    rebuilt=bytes(mapping[y>=cut][p]for y,row in enumerate(rendered)for p in row)
    assert max(rebuilt)<=255
    assert all(banks[y>=cut][rebuilt[y*28+x]-slots]==rendered[y][x]for y in range(rows)for x in range(28))
    def replace(name,data):
        nonlocal source
        arrays[name]=bytes(data);source,n=re.subn(r'const uint8_t '+name+r'\[\] PROGMEM=\{[\d,]*\};','const uint8_t '+name+'[] PROGMEM={'+','.join(map(str,data))+'};',source);assert n==1,name
    replace('direct_world_map',rebuilt)
    if patches:
        rebuilt_patch=bytearray(arrays['direct_dynamic_patches'])
        for i,y,p in patches:rebuilt_patch[i]=mapping[y>=cut][p]
        replace('direct_dynamic_patches',rebuilt_patch)
        assert all(banks[y>=cut][rebuilt_patch[i]-slots]==p for i,y,p in patches)
    # Shared patterns form one physical suffix/prefix, exactly as before.
    prefix=upper[:len(upper)-len(common)]
    asm='.section .progmem.data.packed,"a",@progbits\n.global direct_background_tiles\n.global direct_background_upper\ndirect_background_tiles:\ndirect_background_upper:\n'
    def lines(tiles):return ''.join('.byte '+','.join('lo8(direct_pair_lut+'+str(v)+')'for v in p)+'\n'for p in tiles)
    asm+=lines(prefix)+'.global direct_background_lower\ndirect_background_lower:\n'+lines(lower)
    target=folder/'tiles.S'
    if target.read_text()!=asm:target.write_text(asm)
    config=re.sub(r'DIRECT_TILES \d+','DIRECT_TILES '+str(slots),config);config=re.sub(r'DIRECT_BANK_CUT \d+','DIRECT_BANK_CUT '+str(cut),config)
    config+='\n#define DIRECT_COMPACT_KEYS 1\n#define DIRECT_VRAM_BYTES '+str(532 if course==3 else 644)+'\n'
    if course==3:config+='#define DIRECT_RGB_REVERSE 1\n#define DIRECT_TILE_COW 1\n#define DIRECT_TILE_COW_CACHE 1\n'
    manifest=json.loads((folder/'manifest_source.json').read_text());manifest.update(bank_cut=cut,bank_tiles=[len(upper),len(lower)],ram_tile_slots=slots)
    (folder/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    proof=dict(lossless=True,course=course,old_cut=oldcut,new_cut=cut,ram_tiles=slots,banks=[len(upper),len(lower)],background_cells_checked=len(world),dynamic_cells_checked=len(patches),physical_background_bytes=32*(len(prefix)+len(lower)),old_physical_background_bytes=len(full))
    (folder/'tile-layout.json').write_text(json.dumps(proof,indent=2)+'\n')
    return source,config
