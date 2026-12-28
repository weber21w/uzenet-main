#!/usr/bin/env python3
"""Check generated graphics bytes against the linked game's actual flash."""
from pathlib import Path
import sys,subprocess,tempfile,json,argparse
root=Path(__file__).resolve().parents[2];sys.path.insert(0,str(root/'tools'))
from validate_graphics_contract import asm_symbol_values,array_values
parser=argparse.ArgumentParser();parser.add_argument('--elf',type=Path,default=root/'arcade/game-default/DIGDUG-arcade-game.elf');args=parser.parse_args()
elf=args.elf
symbols={parts[2]:int(parts[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(parts:=line.split())==3}
with tempfile.TemporaryDirectory() as t:
    binary=Path(t)/'game.bin';subprocess.run(['avr-objcopy','-O','binary','-R','.eeprom',str(elf),str(binary)],check=True);flash=binary.read_bytes()
for name,file in [('arcade_game_tiles','game_tiles.s'),('arcade_title_tiles','game_tiles.s'),('arcade_entrance_bot_tiles','game_tiles.s'),('arcade_tutorial_tiles','game_tiles.s'),('sprite_tiles','game_sprite_assets.s'),('bonus_sprite_tiles','game_sprite_assets.s')]:
    data=bytes(asm_symbol_values(root/'arcade/generated'/file,name));actual=flash[symbols[name]:symbols[name]+len(data)]
    assert data==actual,(name,next((n for n,(a,b) in enumerate(zip(data,actual)) if a!=b),None))
for name in ('arcade_score_table','arcade_entrance_offsets'):
    data=bytes(array_values(root/'arcade/generated/game_assets.inc',name))
    assert flash[symbols[name]:symbols[name]+len(data)]==data,(name,'relocated table differs')
meta=json.loads((root/'arcade/generated/game-assets.json').read_text())
original=asm_symbol_values(root/'data/graphics/generated_assets.S','sprite_tiles')
packed=asm_symbol_values(root/'arcade/generated/game_sprite_assets.s','sprite_tiles')
old_frames=array_values(root/'data/graphics/maps/spritemaps.inc','sprite_frames')
new_frames=array_values(root/'arcade/generated/game_sprite_frames.inc','sprite_frames')
assert len(old_frames)==len(new_frames)==572
assert flash[symbols['sprite_frames']:symbols['sprite_frames']+572]==bytes(new_frames), 'Linked frame table differs from generated art'
for frame in meta['used_actor_frames']:
    if 104<=frame<116:continue # Native flames are checked directly against ROM/PROM below.
    at=frame*4 if frame<116 else 116*4+(frame-116)*9
    for old,new in zip(old_frames[at:at+(4 if frame<116 else 9)],new_frames[at:at+(4 if frame<116 else 9)]):
        if old==255:assert new==255
        else:assert bytes(original[old*32:old*32+32])==bytes(packed[new*32:new*32+32]),(frame,old,new)
from native_flame_reference import pixels as native_flame_pixels
from blitter_runner import fast_to_standard
from validate_mode13_blitter import EXT_TO_STD
standard=fast_to_standard(packed,EXT_TO_STD)
flags=array_values(root/'data/graphics/maps/generated.inc','sprite_frame_flags')
assert flash[symbols['sprite_frame_flags']:symbols['sprite_frame_flags']+len(flags)]==bytes(flags), 'Linked frame flags differ'
for frame in range(104,116):
    expected=native_flame_pixels(root,44+(frame-104)%6,frame<110)
    for y in range(16):
        for x in range(16):
            tile=new_frames[frame*4+(y//8)*2+x//8];sx=(x&7)^(7 if flags[frame]&1 else 0);sy=(y&7)^(7 if flags[frame]&2 else 0)
            actual=15 if tile==255 else (standard[tile*32+sy*4+sx//2]>>(4*(sx&1)))&15
            assert actual==expected[y][x],('Native flame pixel',frame,x,y,actual,expected[y][x])
uze=elf.with_suffix('.uze').read_bytes();payload=(root/'arcade/generated/flame-assets.bin').read_bytes()
assert uze[:6]==b'UZEBOX' and int.from_bytes(uze[0x195:0x199],'little')==len(payload)==736
assert uze[0x199]==2 and len(uze)==512+61440+len(payload)
assert uze[512:512+len(flash)]==flash and uze[512+len(flash):512+61440]==bytes([255])*(61440-len(flash))
assert uze[512+61440:]==payload
for n,slot in enumerate(meta['native_flames']['atlas_slots']):assert bytes(packed[slot*32:(slot+1)*32])==payload[n*32:(n+1)*32]
print('Native flames: PASS (all3072 frame pixels, both directions, ROM2C..31/CLUT5; single padded UZE with matching736-byte dependency)')
assert not set(range(10))&set(meta['sprite_source_indices']),'unused legacy digits retained'
for old in range(166,172):
    new=meta['sprite_source_indices'].index(old)
    assert bytes(original[old*32:old*32+32])==bytes(packed[new*32:new*32+32])
# The sparse horizontal-hose classifier is an instruction immediate, so
# graphics-byte identity alone cannot catch a stale atlas index there.
start=symbols['BlitSpriteExtended'];prefix=flash[start:start+64]
classified=[((word>>4)&240)|(word&15) for n in range(0,len(prefix),2) if ((word:=int.from_bytes(prefix[n:n+2],'little'))&0xf0f0)==0x5070]
assert classified==[meta['sprite_source_indices'].index(166)],classified
audio=json.loads((root/'arcade/generated/audio-origin.json').read_text())
sound=(root/'assets/arcade/dd1.7').read_bytes()[audio['sound_table_base']:audio['sound_table_end']]
assert flash[symbols['arcade_sound_rom']:symbols['arcade_sound_rom']+len(sound)]==sound
import math
prom_raw=(root/'assets/arcade/136007.110').read_bytes()
gains={1:1.0,2:0.92,3:0.78,4:0.45,5:0.15};waves_list=[]
for w in range(8):
    raw=[(b&15)-7.0 for b in prom_raw[w*32:(w+1)*32]]
    re=[sum(raw[n]*math.cos(2*math.pi*k*n/32) for n in range(32))/32 for k in range(17)]
    im=[sum(raw[n]*math.sin(2*math.pi*k*n/32) for n in range(32))/32 for k in range(17)]
    pts=[sum(2.0*g*(re[k]*math.cos(2*math.pi*k*n/32)+im[k]*math.sin(2*math.pi*k*n/32)) for k,g in gains.items()) for n in range(32)]
    scale=min(1.0,6.2/max(abs(v) for v in pts))
    waves_list.extend(max(-7,min(7,int(round(v*scale))))&255 for v in pts)
waves=bytes(waves_list)
assert flash[symbols['namco_waves']:symbols['namco_waves']+256]==waves
print('Linked game graphics: PASS (all five generated banks match actual ELF flash bytes; all retained non-flame actor quadrants and six hose tiles match their source; unused legacy digits removed)')
print(f'Linked sound assets: PASS ({len(sound)} original table/note bytes and all 256 waveform samples match supplied ROM/PROM)')
