"""Original NES eight-neighbor wall shape and metatile tables."""
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 b=(ROOT/'build/monsters/mapped.cpu').read_bytes()
 # Deduplicate identical eight-entry rows, preserving all 256 masks.
 shape=b[0xba90:0xbb90];rows=[];indices=[]
 for i in range(0,256,8):
  row=shape[i:i+8]
  if row not in rows:rows.append(row)
  indices.append(rows.index(row)*8)
 assert bytes(rows[indices[i>>3]//8][i&7] for i in range(256))==shape
 tables={'wall_shape_rows':bytes(indices),'wall_shape':b''.join(rows),
         'wall_dx':b[0xb3eb:0xb3f3],'wall_dy':b[0xb3e3:0xb3eb],
         'wall_art':bytes(b[a+i] for i in range(1,95) for a in (0xb54e,0xb62b,0xb708,0xb7e5))}
 prefix='#if GAUNTLET_TAS_COMPAT\n#define WALL_ROW_STORAGE PROGMEM\n#else\n#define WALL_ROW_STORAGE __attribute__((section(".progmem.data.bg_encode")))\n#endif\n'
 text='/* Generated from NES $adac and wall art tables. */\n'+prefix
 for n,v in tables.items():
  text+='static const u8 '+n+'[] '+('WALL_ROW_STORAGE' if n=='wall_shape_rows' else 'PROGMEM')+'={'+','.join(map(str,v))+'};\n'
  if n=='wall_shape_rows':text+='#undef WALL_ROW_STORAGE\n'
 (ROOT/'wall_data.h').write_text(text)
if __name__=='__main__':main()
