"""Check the linked asset contract for low-byte-only rabbit source stepping."""
from pathlib import Path
import re,subprocess,sys,tempfile
root=Path(__file__).resolve().parents[1]
elf=Path(sys.argv[1]);symbols={}
for line in subprocess.check_output(['avr-nm','-S',elf],text=True).splitlines():
    parts=line.split()
    if len(parts)==4:symbols[parts[3]]=(int(parts[0],16),int(parts[1],16))
address,size=symbols['jnb_m18_player_pixels']
nm=subprocess.check_output(['avr-nm',elf],text=True)
packed=bool(re.search(r'\bM18PackedSourceRows$',nm,re.M))
assert address%16==0 and size==9*256//(2 if packed else 1),'Rabbit source must encode nine aligned logical 16x16 frames'
if packed:
    with tempfile.TemporaryDirectory(prefix='jnb-packed-proof-') as tmp:
        p=Path(tmp)/'flash.bin';subprocess.run(['avr-objcopy','-O','binary','-R','.eeprom',elf,p],check=True);flash=p.read_bytes()
    stored=flash[address:address+size];expanded=bytes(n for v in stored for n in (v&15,v>>4))
    body=(root/'data/mode18_sprites.inc').read_text().split(' jnb_m18_player_pixels[',1)[1].split('{',1)[1].split('}',1)[0]
    original=bytes(int(n,16) for n in re.findall(r'0x([0-9a-fA-F]+)',body))
    assert expanded==original and len(expanded)==2304,'Packed artwork differs from original material IDs'
    spring,size=symbols['jnb_audio_spring_rows'];assert size==480
    table=[int.from_bytes(flash[i:i+2],'little') for i in range(spring,spring+size,2)]
    body=(root/'data/audio/layout.h').read_text().split('jnb_audio_spring_rows[]',1)[1].split('{',1)[1].split('}',1)[0]
    original=[int(n,16) for n in re.findall(r'0x([0-9a-fA-F]+)',body)]
    assert len(original)==288
    assert all(table[index*48:(index+1)*48]==original[frame*48:(frame+1)*48] for frame,index in enumerate([0,1,2,3,1,4]))
logical_base=address*(2 if packed else 1)
assert logical_base+2304<=65536,'Packed logical addresses must fit in 16 bits'
assert all((logical_base+frame*256+row*16)%16==0 for frame in range(9) for row in range(16))
for path in ['data/mode18_sprites.inc','tools/build_assets.py']:
    assert '__attribute__((aligned(16))) jnb_m18_player_pixels' in (root/path).read_text(),path
# Every gameplay descriptor selects frame*256 from this same asset base.
game=(root/'JumpnBump.c').read_text()
assert 's->pixels = &jnb_m18_player_pixels[(u16)local * JNB_M18_PLAYER_PIXELS_PER_FRAME];' in game
assert '#define JNB_M18_PLAYER_PIXELS_PER_FRAME 256' in (root/'data/mode18_sprites.inc').read_text()
assert re.search(r'\bM18ByteStepSourceRows$',nm,re.M),'Optimized blitter marker missing'
print(f'PASS source-row alignment: nine 16x16 frames at 0x{address:04x}; 144 rows cannot cross a flash page')
