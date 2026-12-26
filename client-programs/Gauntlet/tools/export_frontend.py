"""Pack captured NES frontend screens for the shared SPI panorama renderer.

Screens retain 240x224 native pixels (eight overscan pixels cropped per side).
Four background palettes plus 31 cached full-colour tiles cover the artwork;
Least-error exceptional tiles and excess mixed-portrait colours are reduced.
"""
from pathlib import Path
from collections import Counter
from itertools import combinations
import json,re,struct
from PIL import Image,ImageDraw
from export_audio import Driver,encode
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'default';BUILD=ROOT/'build/frontend'
WIDTH=240;HEIGHT=224;STRIDE=62
BG=16;PAIR=1040;MAP=1297;TILES=2165;PIXELS=3189;MUSIC=17077

def crc16(data):
 crc=65535
 for value in data:
  crc^=value
  for _ in range(8):crc=(crc>>1)^(0xa001 if crc&1 else 0)
 return crc

def rgb(c):return ((c&7)*255//7,((c>>3)&7)*255//7,(c>>6)*85)
def dac(c):r,g,b=c;return round(r*7/255)|(round(g*7/255)<<3)|(round(b*3/255)<<6)
def table(file,name):return list(map(int,re.search(name+r'\[\d+\][^=]*=\{([^}]+)',file).group(1).split(',')))
def text(im,x,y,value,color=(252,252,252)):
 # Use the captured NES menu's eight-pixel character cells, matching the
 # existing PLAYER/PLAYERS labels rather than the compact diagnostic font.
 ppu=(BUILD/'players1.ppu').read_bytes();d=ImageDraw.Draw(im)
 for n,c in enumerate(value):
  if 'A'<=c<='Z':tile=(ord(c)-ord('A')+10)*16
  elif '0'<=c<='9':tile=(ord(c)-ord('0'))*16
  else:tile=None
  if tile is not None:
   for yy in range(8):
    for xx in range(8):
     bit=7-xx
     ink=((ppu[tile+yy]>>bit)&1)|(((ppu[tile+yy+8]>>bit)&1)<<1)
     d.point((x+n*8+xx,y+yy),fill=color if ink==2 else (0,0,0))

def music(sound):
 d=Driver();d.call(0x8035,sound);states=[];initial=None
 for frame in range(10000):
  d.call(0x8062);key=bytes(d.mem[0x699:0x6a5])+bytes(d.mem[0x6b7:0x6bd])
  if frame>1000 and key==initial:break
  if initial is None:initial=key
  state=d.state();states.append(state)
  if frame>30 and not any(state[c*4] for c in range(4)) and not any(d.mem[0x6cf:0x6d5]):break
 else:raise ValueError(('No menu music ending/loop',sound))
 (BUILD/f'music-{sound}.bin').write_bytes(b''.join(states))
 return bytes(encode(states)),len(states)

def pack(index,im,audio,destination=None):
 codec=json.loads((ROOT/'tools/codec.json').read_text())['s240_bg_encode']
 source=(ROOT/'player_codec.h').read_text();pair_encode=table(source,'pair_encode');pair_sequence=table(source,'pair_sequence')
 bg_sequence=table((OUT/'level.h').read_text(),'bg_sequence')
 px=list(map(dac,im.getdata()));original_px=px[:]
 # Separate logo inks from identical colours elsewhere in the illustration.
 from export_level import RGB
 inks=[]
 if index==0:
  samples=[list(Image.open(p).convert('RGB').crop((8,0,248,224)).getdata()) for p in sorted((ROOT/'build/visual-issues').glob('title-*.png'))]
  assert len(samples)==32, 'Run capture_visual_issues.lua for the title mask'
  sequences={};animated=bytearray(WIDTH*HEIGHT)
  for n in range(WIDTH*HEIGHT):
   sequence=tuple(dac(frame[n]) for frame in samples)
   if len(set(sequence))>1:
    tag=sequences.setdefault(sequence,len(sequences)+1)
    px[n]=tag;animated[n]=1
  assert len(sequences)==8
  inks=[sequence[0] for sequence in sequences]
  (BUILD/'title-animation.json').write_text(json.dumps(list(sequences)))
 visible=lambda c:inks[c-1] if index==0 and 1<=c<=8 else c
 colors=sorted(set(px)|{0,255})
 if len(colors)>16:
  frequency=Counter(px);keep={0,255}|(set(range(1,9)) if index==0 else set());colors=sorted(keep|set(sorted((c for c in colors if c not in keep),key=lambda c:-frequency[c])[:16-len(keep)]))
  nearest={c:min((v for v in colors if index!=0 or (1<=c<=8)==(1<=v<=8)),key=lambda v:sum((a-b)**2 for a,b in zip(rgb(visible(c)),rgb(visible(v))))) for c in set(px)}
  px=[c if c in colors else nearest[c] for c in px]
 colors+= [0]*(16-len(colors));global_index={c:colors.index(c) for c in set(colors)}
 tiles=[bytes(px[(y+j)*WIDTH+x+i] for j in range(8) for i in range(8)) for y in range(0,HEIGHT,8) for x in range(0,WIDTH,8)]
 counts=Counter(frozenset(t) for t in tiles);remaining=dict(counts);pals=[]
 for _ in range(4):
  best=max(combinations(sorted(set(colors)),4),key=lambda p:sum(n for s,n in remaining.items() if s<=set(p)))
  pals.append(best);remaining={s:n for s,n in remaining.items() if not s<=set(best)}
 distances={(a,b):(100000000 if index==0 and a!=b and (1<=a<=8 or 1<=b<=8) else 0)+sum((x-y)**2 for x,y in zip(rgb(visible(a)),rgb(visible(b)))) for a in colors for b in colors}
 choices=[]
 for tile in tiles:
  options=[]
  for palette in pals:
   mapped=[min(range(4),key=lambda j:distances[c,palette[j]]) for c in tile]
   error=sum(distances[c,palette[v]] for c,v in zip(tile,mapped));options.append((error,mapped))
  p=min(range(4),key=lambda p:options[p][0]);choices.append((options[p][0],p,options[p][1]))
 exceptional=sorted({t:max(e for tt,(e,_,_) in zip(tiles,choices) if tt==t) for t,(error,_,_) in zip(tiles,choices) if error}.items(),key=lambda v:-v[1])
 overlays={t:i for i,(t,e) in enumerate(exceptional[:31])}
 payload=bytearray(MUSIC-BG);payload[:1024]=bytes(pals[p][bg_sequence[b]] for p in range(4) for b in range(256))
 payload[PAIR-BG:PAIR-BG+257]=bytes(colors[i] for i in pair_sequence)
 expected=bytearray(WIDTH*HEIGHT);ink_pixels=bytearray(WIDTH*HEIGHT);changed=0
 for n,(tile,(_,p,mapped)) in enumerate(zip(tiles,choices)):
  tx,ty=n%30,n//30;slot=overlays.get(tile)
  payload[MAP-BG+ty*31+tx]=96+slot*4 if slot is not None else 1+p
  for y in range(8):
   for h in range(2):
    values=mapped[y*8+h*4:y*8+h*4+4];v=sum(c<<(6-j*2) for j,c in enumerate(values))
    payload[PIXELS-BG+(ty*8+y)*STRIDE+tx*2+h]=codec[v]
   if slot is not None:
    for x in range(0,8,2):payload[TILES-BG+slot*32+y*4+x//2]=pair_encode[global_index[tile[y*8+x]]*16+global_index[tile[y*8+x+1]]]
   for x in range(8):
    value=tile[y*8+x] if slot is not None else pals[p][mapped[y*8+x]]
    ink_pixels[(ty*8+y)*WIDTH+tx*8+x]=value
    expected[(ty*8+y)*WIDTH+tx*8+x]=visible(value);changed+=visible(value)!=original_px[(ty*8+y)*WIDTH+tx*8+x]
 # Use the original right-pointing orange cursor on the player-count screen.
 if index==0:
  assert all(not 1<=c<=8 or animated[n] for n,c in enumerate(ink_pixels)), 'A static NES pixel was animated'
  assert all(not animated[n] or c==px[n] for n,c in enumerate(ink_pixels)), 'A title animation sequence was lost'
 cursor=Image.open(BUILD/'players1.png').convert('RGB').crop((88,160,96,168))
 for y in range(8):
  for x in range(0,8,2):
   # Slot 31 is the count-screen arrow, or an opaque black portrait wipe.
   values=[dac(cursor.getpixel((xx,y))) if index==1 else 0 for xx in (x,x+1)]
   payload[TILES-BG+31*32+y*4+x//2]=pair_encode[global_index[values[0]]*16+global_index[values[1]]]
   if index==1:
    white=[255 if v else 0 for v in values]
    payload[TILES-BG+30*32+y*4+x//2]=pair_encode[global_index[white[0]]*16+global_index[white[1]]]
 for y in range(28):payload[MAP-BG+y*31+30]=payload[MAP-BG+y*31+29]
 payload+=audio
 header=struct.pack('<4sBBHH6x',b'GFM1',index,len(overlays),len(audio),crc16(payload))
 (destination or OUT/f'FRNT{index:03}.DAT').write_bytes(header+payload)
 preview=Image.new('RGB',(WIDTH,HEIGHT));preview.putdata(list(map(rgb,expected)));preview.save(BUILD/f'screen-{index}.png')
 (BUILD/f'screen-{index}.dac').write_bytes(expected)
 (BUILD/f'inks-{index}.dac').write_bytes(ink_pixels)
 (BUILD/f'palette-{index}.bin').write_bytes(bytes(c for p in pals for c in p)+bytes(colors))
 return dict(screen=index,bytes=len(header+payload),cached_tiles=len(overlays),palette_reduced_pixels=changed,total_pixels=len(px),music_bytes=len(audio))

def archive(report,title_music):
 records=[];tiles={};bank=bytearray()
 for item in report:
  i=item['screen'];data=(OUT/f'FRNT{i:03}.DAT').read_bytes();record=bytearray((BUILD/f'palette-{i}.bin').read_bytes())
  for ty in range(28):
   for tx in range(30):
    desc=data[MAP+ty*31+tx]
    tile=b''.join(data[PIXELS+(ty*8+y)*62+tx*2:PIXELS+(ty*8+y)*62+tx*2+2] for y in range(8))
    if tile not in tiles:tiles[tile]=len(tiles);bank.extend(tile)
    value=0x8000+((desc-96)//4) if desc>=96 else tiles[tile]+((desc-1)<<12)
    record.extend(struct.pack('<H',value))
  record.extend(data[TILES+slot*32+y*4+x] for y in range(8) for slot in range(32) for x in range(4))
  assert len(record)==2736;records.append(record)
 from export_level import RGB
 sequences=json.loads((BUILD/'title-animation.json').read_text())
 palette=(BUILD/'palette-0.bin').read_bytes()
 cycles=b''.join(bytes(sequences[c-1][phase] if 1<=c<=8 else c for c in palette) for phase in range(32))
 menu_music=(OUT/'FRNT001.DAT').read_bytes()[MUSIC:]
 # Original talking mouth: eight cached tiles per pose in free slots 16..23.
 assert report[1]['cached_tiles']<=16
 colors=(BUILD/'palette-1.bin').read_bytes()[16:]
 pair_encode=table((ROOT/'player_codec.h').read_text(),'pair_encode')
 mouths=[]
 for frame in (196,132,156):
  im=Image.open(ROOT/f'build/transitions/count-{frame:03d}.png').convert('RGB')
  pixels=[dac(c) for c in im.crop((112,104,144,120)).getdata()]
  mouths.append(bytes(pair_encode[colors.index(pixels[(ty*8+y)*32+tx*8+x])*16+colors.index(pixels[(ty*8+y)*32+tx*8+x+1])] for y in range(8) for ty in range(2) for tx in range(4) for x in (0,2,4,6)))
 talking=b''.join(mouths)
 # Confirmation cue is needed before level data has been loaded. Keep its
 # decoded stream beside the frontend art instead of spending cartridge flash.
 from export_audio import capture
 from sfx_storage import compact
 confirm=compact(encode(capture(0x26)[0]),1)
 payload=b''.join(records)+bank+cycles+title_music+menu_music+talking+confirm
 base=32768;tilebase=base+16+len(records)*2736;cyclebase=tilebase+len(bank);musicbase=cyclebase+len(cycles)
 # Default cold readers use these proven bank bounds to avoid wide setup.
 assert tilebase>=65536 and cyclebase<=131072
 assert all((base+16+i*2736)>>16==(base+16+i*2736+1711)>>16 for i in range(len(records)))
 assert base+16+len(payload)<123000
 header=struct.pack('<4sIHH4x',b'GFA1',len(payload),crc16(payload),len(records))
 (OUT/'FRNTALL.DAT').write_bytes(header+payload)
 defines=dict(FRONT_ARCHIVE=base,FRONT_SIZE=len(payload)+16,FRONT_RECORD=2736,FRONT_TILE_BANK=tilebase,FRONT_CYCLES=cyclebase,FRONT_TITLE_MUSIC=musicbase,FRONT_TITLE_SIZE=len(title_music),FRONT_MUSIC_SIZE=len(title_music)+len(menu_music),FRONT_AUDIO=123000,FRONT_MAP=28672,FRONT_BUFFER=13888)
 defines['FRONT_CONFIRM']=base+16+len(payload)-len(confirm)
 defines['FRONT_MOUTHS']=defines['FRONT_CONFIRM']-len(talking)
 (ROOT/'frontend_data.h').write_text('/* Generated menu atlas addresses. */\n#pragma once\n#ifdef __ASSEMBLER__\n'+''.join(f'#define {k} {v}\n' for k,v in defines.items())+'#else\n'+''.join(f'#define {k} {v}UL\n' for k,v in defines.items())+'#endif\n')
 return dict(bytes=len(payload)+16,unique_tiles=len(tiles),spi_end=base+16+len(payload))

def main():
 import argparse
 parser=argparse.ArgumentParser();parser.add_argument('--uzenet',type=int,default=1);args=parser.parse_args()
 BUILD.mkdir(exist_ok=True)
 title=Image.open(BUILD/'title.png').convert('RGB').crop((8,0,248,224))
 count=Image.open(BUILD/'players1.png').convert('RGB').crop((8,0,248,224))
 # Two extra tile rows hold 1..4 local players plus Uzenet inside the menu box.
 bottom=count.crop((64,192,176,200));side=count.crop((64,184,176,192))
 count.paste(side,(64,192));count.paste(side,(64,200));count.paste(bottom,(64,208))
 ImageDraw.Draw(count).rectangle((80,160,167,199),fill=(0,0,0))
 text(count,88,160,'1 PLAYER')
 text(count,88,168,'2 PLAYERS')
 text(count,88,176,'3 PLAYERS')
 text(count,88,184,'4 PLAYERS')
 if args.uzenet:text(count,88,192,'UZENET')
 directions=['up','left','down','right']
 heroes=[Image.open(ROOT/'build/characters'/f'{d}-menu.png').convert('RGB').crop((8,0,248,224)) for d in directions]
 screens=[title,count]
 # Single-player selection uses the original captured screen unchanged.
 # The unused second-player portrait remains empty, without a name label.
 screens.extend(hero.copy() for hero in heroes)
 for first in heroes:
  for second in heroes:
   im=first.copy();im.paste(second.crop((32,16,96,120)),(144,16));im.paste(second.crop((24,144,64,200)),(184,144));screens.append(im)
 screens.append(Image.open(BUILD/'heroes.png').convert('RGB').crop((8,0,248,224)))
 title_music,title_frames=music(8);menu_music,menu_frames=music(1)
 assert max(len(title_music),len(menu_music))<=23748
 report=[pack(i,im,title_music if i==0 else menu_music) for i,im in enumerate(screens)]
 atlas=archive(report,title_music)
 (BUILD/'export.json').write_text(json.dumps(dict(screens=report,atlas=atlas,title_music_frames=title_frames,menu_music_frames=menu_frames),indent=2))
 print(json.dumps(report,indent=2))
if __name__=='__main__':main()
