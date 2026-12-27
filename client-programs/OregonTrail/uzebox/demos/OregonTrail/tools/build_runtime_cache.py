#!/usr/bin/env python3
"""Build the resident + cold OREGON85.UZE dependency from original disk assets."""
from pathlib import Path
import argparse,json,struct,hashlib,re
SECTOR=512; HEADER_SIZE=512; MAGIC=b'OTC1'; VERSION=1; SIDE=1; ENTRY_SIZE=16
DERIVED=[('FIRSTTITLE ','startup/FIRST_TITLE_STRIP.hgr'),('FIRSTFLRSH ','startup/FIRST_FLOURISH_STRIP.hgr'),('FIRSTTOP10 ','startup/FIRST_TOP_TEN_STRIP.hgr'),('UZEBLOB    ','runtime/UZEBLOB.BIN')]
def fnv1a32(data):
    h=0x811C9DC5
    for b in data: h=((h^b)*0x01000193)&0xffffffff
    return h
def norm11(name):
    b=name.upper().encode('ascii');
    if len(b)>11: raise ValueError(name)
    return b.ljust(11,b' ')
def macro_name(name): return re.sub(r'[^A-Z0-9]+','_',name.upper()).strip('_')
def main():
    ap=argparse.ArgumentParser(); ap.add_argument('side1',type=Path); ap.add_argument('generated',type=Path); ap.add_argument('outdir',type=Path); ap.add_argument('--side2',type=Path); a=ap.parse_args(); a.outdir.mkdir(parents=True,exist_ok=True)
    entries=[]
    cold_entries=[]
    # The exact boot title is deliberately cold. Startup streams it directly
    # into SPI-RAM bank 0 after resident bank-1 preload. Both SD operations run
    # with rendering disabled because SD and HGR share the hardware SPI bus.
    boot_title=a.generated/'startup/MECC_TITLE_EXACT.hgr'
    if not boot_title.exists(): raise SystemExit(f'missing {boot_title}')
    cold_entries.append(dict(name='BOOT_TITLE_HGR',path=boot_title,source='data/generated/startup/MECC_TITLE_EXACT.hgr'))
    menu_manifest=json.loads((a.generated/'menu_pages/manifest.json').read_text())
    for page in menu_manifest['pages']:
        name=page['name'];p=a.generated/f'menu_pages/{name}.pck'
        cold_entries.append(dict(name='UI_'+name.upper()+'_PCK',path=p,source=f'data/generated/menu_pages/{name}.pck'))
    for name,rel in DERIVED:
        p=a.generated/rel
        if not p.exists(): raise SystemExit(f'missing {p}')
        entries.append(dict(name=name.rstrip(),id=norm11(name),flags=1,path=p,source=rel))
    # Keep the landmark picture/music lookup in the same resident payload.
    # Offsets are filled after both resident and cold positions are known.
    landmarks=a.outdir/'LMMETA.BIN';landmarks.write_bytes(bytes(17*10))
    entries.append(dict(name='LMMETA.BIN',id=norm11('LMMETA.BIN'),flags=1,path=landmarks,source='sd/LMMETA.BIN'))
    cold_side1={'L0.PCK','L1.PCK','L2.PCK','L3.PCK','L4.PCK','M0.PCK'}
    for p in sorted(a.side1.iterdir(),key=lambda q:q.name.upper()):
        if not p.is_file() or p.name=='manifest.json': continue
        ent=dict(name=p.name,path=p,source=f'reference/extracted/side1/{p.name}')
        if p.name in cold_side1:
            cold_entries.append(ent)
        else:
            entries.append(dict(name=p.name,id=norm11(p.name),flags=0,path=p,source=ent['source']))
    # Disk-2 talk data and the tiny landmark tunes are worth keeping resident.
    # Full-screen L5..L17 PCK files are larger and live in the cold dependency
    # section after the <=64 KiB preload image; they are streamed on demand.
    if a.side2:
        p=a.side2/'OREGON2.SEQ'
        if not p.exists(): raise SystemExit(f'missing {p}')
        entries.append(dict(name=p.name,id=norm11(p.name),flags=0,path=p,source='reference/extracted/side2/OREGON2.SEQ'))
        late_music=[]; late_blob=bytearray()
        for i in range(5,18):
            mp=a.side2/f'MS{i}.BIN'
            if not mp.exists(): raise SystemExit(f'missing {mp}')
            late_music.append((i,len(late_blob),len(mp.read_bytes())))
            late_blob += mp.read_bytes()
            lp=a.side2/f'L{i}.PCK'
            if not lp.exists(): raise SystemExit(f'missing {lp}')
            cold_entries.append(dict(name=lp.name,path=lp,source=f'reference/extracted/side2/{lp.name}'))
        mslate=a.outdir/'MSLATE.BIN'; mslate.write_bytes(late_blob)
        entries.append(dict(name='MSLATE.BIN',id=norm11('MSLATE.BIN'),flags=1,path=mslate,source='sd/MSLATE.BIN'))
    else:
        late_music=[]
    if 32+len(entries)*ENTRY_SIZE>HEADER_SIZE: raise SystemExit('directory > sector')
    payload=bytearray(); manifest=[]; off=HEADER_SIZE
    for e in entries:
        data=e['path'].read_bytes()
        if off&1: payload.append(0xff); off+=1
        eo=off; payload+=data; off+=len(data)
        manifest.append(dict(name=e['name'],id11=e['id'].decode(),flags=e['flags'],offset=eo,length=len(data),source=e['source'],sha256=hashlib.sha256(data).hexdigest()))
    unp=HEADER_SIZE+len(payload); sectors=(unp+511)//512; total=sectors*512
    if total>65536: raise SystemExit(f'{total} > 64K bank')
    h=bytearray([0xff]*512); h[:4]=MAGIC; h[4]=VERSION; h[5]=SIDE; h[6]=len(entries); h[7]=ENTRY_SIZE
    struct.pack_into('<H',h,8,unp); struct.pack_into('<H',h,10,sectors); h[12:16]=bytes(4); h[16:24]=b'DISK1RAW'; h[24:32]=b'FIRSTIMA'
    d=32
    for m,e in zip(manifest,entries):
        h[d:d+11]=e['id']; h[d+11]=e['flags']; struct.pack_into('<H',h,d+12,m['offset']); struct.pack_into('<H',h,d+14,m['length']); d+=16
    preload=h+payload; preload+=b'\xff'*(total-len(preload)); checksum=fnv1a32(preload); struct.pack_into('<I',preload,12,checksum)

    dependency=bytearray(preload)
    cold_manifest=[]
    for e in cold_entries:
        if len(dependency)&1: dependency.append(0xff)
        eo=len(dependency); data=e['path'].read_bytes(); dependency+=data
        cold_manifest.append(dict(name=e['name'],offset=eo,length=len(data),source=e['source'],sha256=hashlib.sha256(data).hexdigest()))
    resident_by_name={m['name']:m for m in manifest}
    cold_by_name={m['name']:m for m in cold_manifest}
    late_by_track={track:(resident_by_name['MSLATE.BIN']['offset']+rel,length) for track,rel,length in late_music}
    table=bytearray()
    for lm in range(1,18):
        picture=cold_by_name.get(f'L{lm}.PCK')
        if not picture:table+=bytes(10);continue
        music=resident_by_name.get(f'MS{lm}.BIN')
        mo,ml=(music['offset'],music['length'])if music else late_by_track[lm]
        table+=struct.pack('<IHHH',picture['offset'],picture['length'],mo,ml)
    lm_entry=resident_by_name['LMMETA.BIN']
    dependency[lm_entry['offset']:lm_entry['offset']+len(table)]=table
    landmarks.write_bytes(table);lm_entry['sha256']=hashlib.sha256(table).hexdigest()
    dependency[12:16]=bytes(4);checksum=fnv1a32(dependency[:total]);struct.pack_into('<I',dependency,12,checksum)

    raft=a.generated/'raft/RAFT.BIN'
    if not raft.exists(): raise SystemExit(f'missing {raft}')
    if len(dependency)&1: dependency.append(0xff)
    raft_offset=len(dependency); raft_data=raft.read_bytes(); dependency+=raft_data
    cold_manifest.append(dict(name='RAFT.BIN',offset=raft_offset,length=len(raft_data),
        source='data/generated/raft/RAFT.BIN',sha256=hashlib.sha256(raft_data).hexdigest()))
    dependency_total=len(dependency)
    (a.outdir/'OTDATA.BIN').write_bytes(dependency)

    inc=['/* AUTO-GENERATED Oregon Trail packed dependency layout. */','#define OTCACHE_BANK 1u',f'#define OTCACHE_VERSION {VERSION}u',f'#define OTCACHE_ENTRY_COUNT {len(entries)}u',f'#define OTCACHE_TOTAL_BYTES {total}u',f'#define OTCACHE_UNPADDED_BYTES {unp}u',f'#define OTCACHE_SECTORS {sectors}u',f'#define OTCACHE_FNV32 0x{checksum:08X}UL',f'#define OTDEPENDENCY_TOTAL_BYTES {dependency_total}UL']
    for m in manifest:
        n=macro_name(m['name']); inc += [f'#define OTCACHE_{n}_OFFSET {m["offset"]}u',f'#define OTCACHE_{n}_LENGTH {m["length"]}u']
    if late_music:
        late_base=next(m['offset'] for m in manifest if m['name']=='MSLATE.BIN')
        for track,rel,length in late_music:
            inc += [f'#define OTCACHE_MS{track}_BIN_OFFSET {late_base+rel}u',f'#define OTCACHE_MS{track}_BIN_LENGTH {length}u']
    for m in cold_manifest:
        n=macro_name(m['name']); inc += [f'#define OTDEP_{n}_OFFSET {m["offset"]}UL',f'#define OTDEP_{n}_LENGTH {m["length"]}u']
    (a.outdir/'runtime_cache.inc').write_text('\n'.join(inc)+'\n')
    (a.outdir/'manifest.json').write_text(json.dumps(dict(format='OTC1',version=VERSION,side=SIDE,header_size=512,preload_bytes=total,total_bytes=dependency_total,sectors=sectors,fnv1a32_zeroed_hash_field=f'{checksum:08x}',entries=manifest,cold_entries=cold_manifest),indent=2)+'\n')
    print(f'OTDATA.BIN: {dependency_total} bytes total; preload {total} bytes / {sectors} sectors / {len(entries)} resident entries; {len(cold_manifest)} cold entries; FNV {checksum:08X}')
if __name__=='__main__': main()
