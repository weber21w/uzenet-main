"""Package all original loader exit choices behind a phase-indexed SD directory."""
from pathlib import Path
import json,hashlib,struct
import export_level as exporter
ROOT=Path(__file__).resolve().parents[1]
def crc16(data,crc=65535):
 for value in data:
  crc^=value
  for _ in range(8):crc=(crc>>1)^ (0xa001 if crc&1 else 0)
 return crc
def main():
 rows=[json.loads(s) for s in (ROOT/'build/level-variants/metadata.jsonl').read_text().splitlines()]
 reports=[];original_out=exporter.OUT
 (ROOT/'build/exit-packs').mkdir(exist_ok=True)
 try:
  for level in sorted({r['level'] for r in rows}):
   entries=[r for r in rows if r['level']==level];count=entries[0]['count'];seed=entries[0]['seed'];salt=entries[0]['salt']
   assert len(entries)==count and [e['variant'] for e in entries]==list(range(count))
   assert all((e['count'],e['seed'],e['salt'])==(count,seed,salt) for e in entries)
   packs=[];variants=[];directory=bytearray(512)
   # Native phase is the first gameplay-update boundary: the NES loader
   # chooses exits before the one NMI immediately preceding that boundary.
   directory[:256]=bytes((((phase-1)&255)^salt)%count for phase in range(256))
   # $8199 calls $c000 before decoding: the resource reader is copied
   # from $c00b into zero page $25..$2e. Its instruction bytes survive
   # until exit selection ($26/$27 are its mutable stream pointer).
   # The old extraction metadata used an unwrapped indexed address.
   address=(0xa8+level*2)&255
   if 0x28<=address<=0x2e:
    source=(ROOT/f'build/levels/{level:03d}.cpu').read_bytes()
    seed=source[0xc00b+address-0x25]
   directory[506]=seed
   directory[508:511]=b'GEX';directory[511]=count
   for entry in entries:
    variant=entry['variant'];exporter.OUT=ROOT/f'build/exit-packs/{level:03d}-{variant:02d}'
    report=exporter.export_level(ROOT/f'build/level-variants/{level:03d}-{variant:02d}',level,quiet=True)
    pack=(exporter.OUT/f'LVL{level:03d}.DAT').read_bytes();pack_crc=crc16(pack);crc=crc16((original_out/'HEROES.DAT').read_bytes()[8:10],pack_crc)
    assert crc and crc not in [v['crc'] for v in variants]
    struct.pack_into('<H',directory,256+variant*2,crc)
    exits=[o['slot'] for o in report['objects'] if o['kind']==16]
    assert len(exits)==1,(level,variant,exits)
    variants.append(dict(variant=variant,crc=crc,pack_crc=pack_crc,exit_slot=exits[0],sha256=hashlib.sha256(pack).hexdigest()))
    packs.append(pack)
   assert len({len(p) for p in packs})==1
   original=(ROOT/f'build/levels/{level:03d}.cpu').read_bytes()
   canonical=next(v['variant'] for v in variants if original[0x400+v['exit_slot']]==16)
   directory[507]=canonical
   data=directory+b''.join(packs);(original_out/f'LVL{level:03d}.DAT').write_bytes(data)
   reports.append(dict(level=level,canonical_variant=canonical,count=count,seed=seed,salt=salt,bytes=len(data),pack_bytes=len(packs[0]),sha256=hashlib.sha256(data).hexdigest(),variants=variants))
   print('Packaged',level,count,'exit variants',flush=True)
 finally:exporter.OUT=original_out
 (original_out/'exit-variants.json').write_text(json.dumps(dict(levels=reports,scope='All original loader exit choices; phase directory implements $83bd. Only one unchanged-size pack occupies SPI RAM.'),indent=2)+'\n')
 summary_path=original_out/'levels.json'
 if summary_path.exists():
  summary=json.loads(summary_path.read_text());by_level={r['level']:r for r in reports}
  for row in summary['levels']:
   if row['id'] in by_level:
    r=by_level[row['id']];row.update(sha256=r['sha256'],exit_variants=r['count'],file_bytes=r['bytes'])
  summary['sd_bytes']=sum(p.stat().st_size for p in original_out.glob('LVL*.DAT'));summary['exit_variant_rooms']=len(reports)
  summary_path.write_text(json.dumps(summary,indent=2)+'\n')
if __name__=='__main__':main()
