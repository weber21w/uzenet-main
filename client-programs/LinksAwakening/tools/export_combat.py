"""Compile one native combat-room fixture. No ROM assets are linked into AVR flash."""
import json,struct
from pathlib import Path
from PIL import Image
from room_pack import read_pack,render_pack
from export_ladx import png_tiles,pack4,rgb_values,dac,SRC
from ladx_rooms import physics_table
from link_sprites import walking_pixels
import hud_assets
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'default/combat'
ROOM='0_45_00_0'
def pack2(p):return bytes(sum(p[i+j]<<(6-j*2) for j in range(4)) for i in range(0,len(p),4))
def main():
 OUT.mkdir(parents=True,exist_ok=True)
 p=read_pack((ROOT/'default/rooms/packs'/f'{ROOM}.RPK').read_bytes());parts=p['parts'];data=bytearray();defs={}
 def add(name,raw):defs[name]=len(data);data.extend(raw)
 def expanded(raw,attr=0):
  values=[(b>>shift)&3 for b in raw for shift in (6,4,2,0)]
  return pack4([c+8 if c and attr&128 else c for c in values])
 bg=b''.join(expanded(parts['background'][r:r+16],parts['attributes'][i]) for i,r in enumerate(p['refs']))
 rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
 hearts=[hud_assets.tile(rom,n,2,False) for n in hud_assets.HEARTS]
 add('BACKGROUND',bg+hud_assets.background(rom,False))
 add('ATTRIBUTES',parts['attributes']+bytes([7]*40))
 flags=physics_table();physical=bytes(flags[o] for o in parts['physical']);add('PHYSICS',physical)
 palettes=bytearray(parts['palettes_dac'][:32]);palettes[28:32]=bytes(hud_assets.PALETTE[:4])
 add('PALETTES',palettes)
 add('HEARTS',b''.join(hearts));add('DIGITS',b''.join(hud_assets.tile(rom,n,1,False) for n in range(0xb0,0xba)))
 sprites=[]
 sprites.extend(walking_pixels((ROOT/'assets/linksawakening.gbc').read_bytes()))
 ep=read_pack((ROOT/'default/rooms/packs/0_2F_00_0.RPK').read_bytes())['parts']['sprites_4bpp']
 def enemy(tile,flip=False):
  half=[c for b in ep[tile*32:(tile+2)*32] for c in (b>>4,b&15)]
  return [half[y*8+(15-x if x>=8 else x)] for y in range(16) for x in range(16)]
 for tile in (0x60,0x62):sprites.append(enemy(tile))
 # Native sword graphics: vertical blade occupies original OAM tiles 04/05.
 src=png_tiles('characters/oam_link_1.cgb.png',sprite=True)
 blade=[src[2+(y//8)*8][(y%8)*8+x] for y in range(16) for x in range(8)]
 sword=Image.new('L',(16,16));sword.putdata([blade[y*8+x-4] if 4<=x<12 else 0 for y in range(16) for x in range(16)])
 for angle in (180,0,90,270):sprites.append(list(sword.rotate(angle).getdata()))
 add('SPRITES',b''.join(pack4([c+(12 if i in (8,9) else 4) if c else 0 for c in s]) for i,s in enumerate(sprites)))
 # Fixed twelve-cell patch sets, 4 phases at the original 16-frame cadence.
 cells=[c for c,r in p['events'][0][1]];assert all([c for c,r in patches]==cells for _,patches in p['events'])
 add('ANIM_CELLS',struct.pack('<'+'H'*len(cells),*cells))
 add('ANIM_DATA',b''.join(expanded(parts['background'][r:r+16],parts['attributes'][c]) for _,patches in p['events'] for c,r in patches))
 defs['ANIM_COUNT']=len(cells);defs['ASSET_BYTES']=len(data)
 assert len(data)<32768
 (OUT/'COMBAT.DAT').write_bytes(data)
 music=(ROOT/'default/music/05.GBR').read_bytes();assert len(music)<32768
 (OUT/'MUSIC.GBR').write_bytes(music);defs['MUSIC_BYTES']=len(music)
 colors=[dac(c) for c in rgb_values((SRC/'data/palettes/default_sprites.asm').read_text())]
 header=''.join(f'#define ASSET_{k} {v}U\n' for k,v in defs.items())
 header+='static const u8 actor_palettes[8] PROGMEM={'+','.join(map(str,colors[:4]+colors[8:12]))+'};\n'
 bounds=[]
 for pixels in sprites:
  ink=[(i%16,i//16) for i,c in enumerate(pixels) if c]
  bounds.append([min(x for x,y in ink),min(y for x,y in ink),max(x for x,y in ink)+1,max(y for x,y in ink)+1])
 header+='static const u8 combat_bounds[][4] PROGMEM={'+','.join('{'+','.join(map(str,b))+'}' for b in bounds)+'};\n'
 header+='static const u8 animated_index[320] PROGMEM={'+','.join(str(cells.index(c) if c in cells else 255) for c in range(320))+'};\n'
 (OUT/'assets.h').write_text(header)
 asm='.section .progmem.data,"a",@progbits\n.balign 256\n.global sprite_masks\nsprite_masks:\n'
 values=[(0 if b>>4 else 240)|(0 if b&15 else 15) for b in range(256)]
 for i in range(0,256,16):asm+=' .byte '+','.join(map(str,values[i:i+16]))+'\n'
 (OUT/'lookup.s').write_text(asm)
 (OUT/'fixture.json').write_text(json.dumps(dict(room=ROOM,offsets=defs,sprites=sprites,actor_palettes=colors[:4]+colors[8:12],animation_cells=cells),indent=2))
 render_pack(p).resize((480,384),Image.Resampling.NEAREST).save(OUT/'room.png')
 print('Combat assets',len(data),'music',len(music))
if __name__=='__main__':main()
