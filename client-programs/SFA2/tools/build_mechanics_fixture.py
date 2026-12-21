"""Build a combat-only asset fixture; its old artwork is not distributable.

Replace resident fighter banks in an existing archive's reserved span. Keep
all other offsets unchanged for fast AVR logic tests between full exports.
"""
import argparse,json,shutil,os
from pathlib import Path
from export_fighter_registry import generate
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--base',type=Path,required=True);p.add_argument('--out',type=Path,required=True)
p.add_argument('--allow-sprite-scratch',action='store_true',help='Logic only: use the padded sprite slots if the new banks outgrow the old span')
p.add_argument('--fresh-tables',action='store_true',help='Overlay the current resident fighter tables as well as the banks')
a=p.parse_args()
base=a.base.resolve();out=a.out.resolve();out.mkdir(parents=True,exist_ok=True)
assert not (base/'DEVELOPMENT-FIXTURE.txt').exists(), 'Use a full asset export as the base; nested fixture boot copies can restore stale banks'
for path in base.iterdir():
 if path.is_file() and (path.suffix in ('.h','.inc') or path.name=='roster-assets.json'):shutil.copyfile(path,out/path.name)
meta=json.loads((base/'assets.json').read_text());pack=bytearray((base/'SFA2.DAT').read_bytes())
start=meta['sagat_offset'];end=meta['fighter_registry_offset']
banks,registry,definitions=generate(out,meta,start,b'')
if len(banks)>end-start:
 assert a.allow_sprite_scratch,(len(banks),end-start)
 assert len(banks)<=2*meta['fighter_bank_bytes'],len(banks)
 # CPU-only tests never fetch sprite pixels. A final full export is required
 # before running the renderer or installing the game; mark this explicitly.
 start=meta['sprite_offset'];banks,registry,definitions=generate(out,meta,start,b'')
 offset=len(pack);pack.extend(banks)
 meta['boot_plan'].append([offset,start,len(banks)])
 meta['sagat_offset']=start
else:pack[start:end]=banks+bytes(end-start-len(banks))
pack[end:end+len(registry)]=registry
meta['fighter_registry']=definitions;meta['sagat_bytes']=len(banks)
if a.fresh_tables:
 os.environ['SFA2_OUTPUT']=str(out)
 from export_fighter_tables import generate as generate_tables
 tables,definitions_tables=generate_tables()
 table_start=meta['fighter_tables_offset']
 table_end=table_start+len(tables)
 # Sprite-scratch fixtures have relocated the old fighter banks. Otherwise
 # a larger table must fit before those banks; no production data is dropped.
 assert table_end<=meta['sagat_offset'] or meta['sagat_offset']==meta['sprite_offset']
 offset=len(pack);pack.extend(tables)
 meta['boot_plan'].append([offset,table_start,len(tables)])
 meta['fighter_tables']=definitions_tables
 offsets={n:table_start+definitions_tables[n]['offset'] for n in
          ('special_damage','special_variance','special_combo_defense')}
 meta['special_table_offsets']=offsets
 (out/'special_assets.h').write_text(''.join(f'#define SPECIAL_TABLE_{n} {v}UL\n' for n,v in offsets.items()))
(out/'assets.json').write_text(json.dumps(meta,indent=2)+'\n');(out/'SFA2.DAT').write_bytes(pack)
(out/'DEVELOPMENT-FIXTURE.txt').write_text('Logic tests only. Art tables are intentionally stale; do not install or publish this archive.\n')
print('Replaced',len(banks),'bytes of resident fighter banks')
