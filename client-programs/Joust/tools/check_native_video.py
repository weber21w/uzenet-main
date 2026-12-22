"""Run the actual AVR kernel in CUzeBox, including crowded semantic views."""
import argparse, subprocess, re
from pathlib import Path
from rip_7800_gfx import write_indexed_png, scale_pixels
from joust_ram_layout import RamLayout
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--emulator',type=Path,required=True)
p.add_argument('--build-dir',type=Path,default=ROOT/'default/native')
p.add_argument('--audio-backend',type=int,choices=[1,2],default=1,help='Exercise SPI sample or synthesized mixer during stress scenes')
p.add_argument('--capture-field',type=int,help='Field for independent DAC/source comparison (maxpool automatically selects a full-pool field)')
p.add_argument('--allow-deferred-birds',action='store_true',help='Record reduced bird visibility in the networking SRAM profile instead of requiring all ten')
p.add_argument('--require-cadence','--require-60fps',dest='require_60fps',action='store_true',help='Require alternating logic/blit fields with stable 60 Hz video')
p.add_argument('--cases',nargs='+',default=['normal','crowded','dense','offsets','large','battle','landing','hazards','tenbirds','groundbirds','spawn','menu','priority','maxpool'],choices=['attract','chat','score','title','normal','crowded','dense','offsets','large','battle','landing','hazards','tenbirds','groundbirds','spawn','menu','priority','maxpool','respawn'])
p.add_argument('--stack-guard',type=int,default=48,choices=range(1,129))
args=p.parse_args()
build=args.build_dir.resolve();emulator=args.emulator.resolve()
syms={line.split()[2]:int(line.split()[0],16) for line in subprocess.check_output(['avr-nm','-n',str(build/'JOUST78.elf')],text=True).splitlines() if len(line.split())==3}
items={'END':'_end','RAM':'ram','BUSY':'joust_native_compositor_busy','STAGE':'joust_native_prepare_stage','VIEW_PC':'joust_native_build_view','FRAME_PC':'joust_native_tick','FREE':'free_tile_index','SPRITE':'i','CELLS':'joust_native_cell_count','SPRITES':'sprites','BANKS':'sprites_tile_banks','VRAM':'vram','PALETTE':'palette','TILES':'ram_tiles','BG':'JoustUzeboxTileBankBg','BG_REMAP':'JoustUzeboxTileBankBgRemap'}
if 'joust_native_object_plan' in syms:
    items['SPRITES']='joust_native_command';items['OBJECT_PLAN']='joust_native_object_plan'
items.update({'BLITS':'joust_native_blit_count','REJECTED':'joust_native_rejected','BIRDS':'joust_native_admitted_birds','PLANNED':'joust_native_planned_tiles'})
items.update({'WORK':'planned_work','ROOM_PC':'JoustSpriteRoom','PLAN_PC':'JoustPlanSprite'})
items.update({'MENU':'joust_frontend_mode','OPTION':'joust_title_option'})
if 'joust_chat' in syms:items['CHAT']='joust_chat'
if 'joust_audio_enabled' in syms:
    items.update({'AUDIO_ENABLE':'joust_audio_enabled','AUDIO_VOICES':'joust_audio_voices'})
# The emulator's SRAM array wraps the final 256 address bytes to index 0.
# The replay command now resides there; END remains an AVR address for guards.
(build/'native_symbols.h').write_text(''.join(f'#define NATIVE_{k} 0x{syms[v]&(4095 if k=="SPRITES" else 0xffff):x}u\n' for k,v in items.items())+('#define NATIVE_CONTROLLER_8BIT 1\n' if 'JoustMapController8' in syms else ''))
inc=build/'headless_include/SDL2';inc.mkdir(parents=True,exist_ok=True)
(inc/'SDL.h').write_text("""#include <stdint.h>
typedef uint32_t Uint32; typedef uint16_t Uint16; typedef uint8_t Uint8; typedef int32_t Sint32;
typedef int32_t SDL_JoystickID;
static inline Uint32 SDL_GetMouseState(int*x,int*y){if(x)*x=0;if(y)*y=0;return 0;}
typedef union SDL_Event{Uint32 type;unsigned char pad[64];}SDL_Event;
#define SDL_QUIT 0x100u
static inline int SDL_PushEvent(SDL_Event*e){return 1;}
""")
sources=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_ctr.c','cu_multitap.c','cu_vdev.c','cu_uart.c']
cmd=['gcc',f'-DNATIVE_TEST_AUDIO_BACKEND={args.audio_backend}',f'-DNATIVE_STACK_GUARD={args.stack_guard}','-std=gnu17','-O2','-ffunction-sections','-fdata-sections','-DHEADLESS=1','-DFLAG_AVR_TIMER1_CLOCK=1','-DFLAG_AVR_GPIO=1','-DFLAG_NOCONSOLE=1','-DFLAG_SELFCONT=1','-DENABLE_ESP=1','-DENABLE_DEBUGGER=1','-DENABLE_MEMORY_TRACE=1',f'-I{inc.parent}',f'-I{emulator}',f'-I{build}',f'-I{ROOT / "include"}',str(ROOT/'tests/native_video_headless.c'),*[str(emulator/s) for s in sources],'-Wl,--gc-sections','-o',str(build/'video_check')]
subprocess.run(cmd,check=True)
subprocess.run(['gcc','-std=c99','-O2',f'-I{ROOT / "kernel/videoMode13"}',str(ROOT/'tests/native_blit_test.c'),'-o',str(build/'blit_check')],check=True)
subprocess.run([str(build/'blit_check')],check=True)
span_elf=build/'span_check.elf';span_hex=build/'span_check.hex'
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-std=gnu99',f'-I{build / "kernel/videoMode13"}',f'-I{ROOT / "tools"}',str(ROOT/'tests/native_span_avr.c'),'-o',str(span_elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(span_elf),str(span_hex)],check=True)
span_symbols={line.split()[2]:int(line.split()[0],16) for line in subprocess.check_output(['avr-nm','-n',str(span_elf)],text=True).splitlines() if len(line.split())==3}
subprocess.run([str(build/'video_check'),str(span_hex),str(span_symbols['span_result']),'span'],check=True)
sfx_elf=build/'sfx_check.elf';sfx_hex=build/'sfx_check.hex'
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-std=gnu99','-ffunction-sections','-fdata-sections',f'-I{ROOT/"include"}',str(ROOT/'tests/native_sfx_avr.c'),str(ROOT/'src/platform_stub.c'),'-Wl,--gc-sections','-o',str(sfx_elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(sfx_elf),str(sfx_hex)],check=True)
sfx_symbols={line.split()[2]:int(line.split()[0],16) for line in subprocess.check_output(['avr-nm','-n',str(sfx_elf)],text=True).splitlines() if len(line.split())==3}
subprocess.run([str(build/'video_check'),str(sfx_hex),str(sfx_symbols['sfx_result']),'sfx'],check=True)
font_elf=build/'font_check.elf';font_hex=build/'font_check.hex'
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-std=gnu99','-DJOUST_NATIVE_VIDEO=1',f'-I{ROOT/"include"}',f'-I{ROOT/"generated"}',f'-I{ROOT/"kernel/videoMode13"}',str(ROOT/'tests/native_text_test.c'),'-Wl,--defsym=__stack=_end+258','-o',str(font_elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(font_elf),str(font_hex)],check=True)
font_symbols={line.split()[2]:int(line.split()[0],16) for line in subprocess.check_output(['avr-nm','-n',str(font_elf)],text=True).splitlines() if len(line.split())==3}
subprocess.run([str(build/'video_check'),str(font_hex),str(font_symbols['font_result']),'font'],check=True)
results=[]
for case in args.cases:
    fields=1320 if case=='groundbirds' else 800 if case in ('attract','chat','tenbirds','maxpool','respawn') else 300
    capture=args.capture_field if args.capture_field is not None else 420 if case=='attract' else 92 if case in ('chat','maxpool') else 30 if case=='spawn' else 120
    result=subprocess.run([str(build/'video_check'),str(build/'JOUST78.hex'),str(build/f'{case}.raw'),case,'60fps' if args.require_60fps else 'cadence',str(fields),'deferred' if args.allow_deferred_birds else 'strict',str(capture)],capture_output=True,text=True)
    if case=='maxpool' and args.capture_field is None:
        full=re.search(r'full pool field=(\d+)',result.stdout)
        # The logged pass completes in the trailing blank interval; the next
        # emulator field contains its first visible scanout.
        if full and int(full[1])+1!=capture:
            capture=int(full[1])+1
            print(f'maxpool selecting verified full-pool capture field {capture}',flush=True)
            result=subprocess.run([str(build/'video_check'),str(build/'JOUST78.hex'),str(build/f'{case}.raw'),case,'60fps' if args.require_60fps else 'cadence',str(fields),'deferred' if args.allow_deferred_birds else 'strict',str(capture)],capture_output=True,text=True)
    print(result.stdout,end='');print(result.stderr,end='')
    (build/f'{case}_video_check.txt').write_text(result.stdout+result.stderr)
    result.check_returncode()
    results.append(result.returncode)

# Compare the actual DAC samples to the tile / palette memory at capture time.
# This catches page-address mistakes and the missing final scanline pixel.
sram=(build/f'{args.cases[0]}.raw.sram').read_bytes();raw=(build/f'{args.cases[0]}.raw').read_bytes()
rom=bytearray([255])*65536;base=0
for line in (build/'JOUST78.hex').read_text().splitlines():
    record=bytes.fromhex(line[1:]);n=record[0];addr=int.from_bytes(record[1:3],'big')
    if record[3]==4:base=int.from_bytes(record[4:6],'big')<<16
    if record[3]==0:rom[base+addr:base+addr+n]=record[4:4+n]
errors=0
score_defs={k:int(v) for k,v in re.findall(r'#define JOUST_SCORE_(\w+) (\d+)',(build/'kernel/joust_score_raster_defs.h').read_text())}
def score_pixel(mem,x,y):
    if not (168<=y<176 and 32<=x<128):return None
    row=syms['vram']&0xffff
    if mem[row+21*20+9]<240:return None
    cell=(x-32)//4
    packed=mem[row+21*20+4+cell//2]
    char=(packed>>(4*(cell&1)))&15
    value=source_7800[((0xcf-(y&7))<<8)+char-0x8000] if 0<char<12 else 0
    sx=(x-32)&3
    lit=((value>>(6-2*sx))&3)==1
    if lit:return mem[(syms['palette']&0xffff)+2*(13 if cell>=13 else 3)]
    return mem[(syms['palette']&0xffff)+2*(original_score_scene[y][x] or 0)]

source_7800=(ROOT/'assets/Joust (USA).bin').read_bytes()
from joust_rom_graphics import _build_scenery
original_score_scene=_build_scenery(False)[4]
pixel_start=int(re.search(r'NATIVE_PIXEL_START (\d+)',(build/'video_config.h').read_text())[1])
height=int((build/'video_config.h').read_text().splitlines()[0].split()[2].rstrip('u'))
def chat_pixel(mem,x,y):
    if 'joust_chat' not in syms or not 176<=y<184:return None
    a=syms['joust_chat']&0xffff
    if not(mem[a+21]&128) or mem[syms['joust_frontend_mode']&0xffff] not in (2,3):return None
    x-=mem[a+25]
    if x<0 or x>=6*(26-mem[a+22]):return 0
    bit=(x//6)*6
    code=((mem[a+bit//8]|(mem[a+bit//8+1]<<8))>>(bit&7))&63
    tile=rom[syms['JoustUzeboxTileBankBgRemap']+32+code]
    pair=rom[syms['JoustUzeboxTileBankBg']+tile*32+(y&7)*4+(x%6)//2]
    return mem[(syms['palette']&0xffff)+pair+(x&1)]
for y in range(height):
    for x in range(160):
        direct=chat_pixel(sram,x,y)
        if direct is None:direct=score_pixel(sram,x,y)
        if direct is not None:expected=direct
        else:
            tile=sram[(syms['vram']&0xffff)+(y//8)*20+x//8]
            addr=(syms['JoustUzeboxTileBankBg'] if tile&128 else syms['ram_tiles']&0xffff)+(tile&127)*32+(y%8)*4+(x%8)//2
            pair=(rom if tile&128 else sram)[addr]
            expected=sram[(syms['palette']&0xffff)+pair+(x&1)]
        errors+=any(raw[(y+20)*2032+pixel_start+9*x+phase]!=expected for phase in range(9))
print(f'AVR DAC: {errors} mismatches in {height*160:,} visible pixels')

# Independently redraw the captured source commands over their flash backgrounds.
# Comparing to RAM pixels alone would miss a compositor that drew wrong pixels.
for case in args.cases:
    mem=(build/f'{case}.raw.sram').read_bytes();dac=(build/f'{case}.raw').read_bytes()
    addr=lambda name:syms[name]&(4095 if syms[name]>=0x800000 else 0xffff)
    backgrounds=(build/f'{case}.raw.bg').read_bytes()
    # Background patches are checked against the ROM display objects, rather
    # than trusting the patched RAM pixels or the native patch recipes.
    from joust_rom_graphics import paint,blank
    layout=RamLayout.from_symbols(syms)
    game_ram=bytes(mem[(addr('ram')+i)&4095] for i in range(layout.size))
    def game(a):
        return layout.read(game_ram,a)
    overrides={11:(0,0x18,game(0x1F5B)),12:(0,0x18,game(0x1F57))}
    for obj,a in ((14,0x1F60),(9,0x1C8A),(5,0x1C34),(3,0x1A71)):
        if game(a+1) in (0x5C,0x7C,0x9C):
            from joust_rom_graphics import asm_table
            overrides[obj]=(game(a),game(a+1),asm_table('BackgroundSpriteXCoordLUT',33)[obj])
    from joust_rom_graphics import asm_table
    for slot,first,objects,coordinate,original in ((16,0x3e,(10,),0x1d46,0x37),(14,0x1c,(2,3),0x1a70,0x2e),(15,0x2d,(1,),0x1a16,0),(15,0x2d,(0,),0x1a1a,0x88)):
        shift=(game(coordinate)-original+128)%256-128
        es=game(0xac+slot)&127
        if first<=es<first+8 and shift in (-1,1):
            for obj in objects:
                lo,pw,x=overrides.get(obj,(asm_table('BackgroundSpriteGfxLoLUT',33)[obj],asm_table('BackgroundSpritePaletteWidthLUT',33)[obj],asm_table('BackgroundSpriteXCoordLUT',33)[obj]))
                overrides[obj]=(lo,pw,(x+shift)&255)
    for obj,a in ((28,0x1FD9),(29,0x1FDD),(23,0x1FC3),(24,0x1FC7),(17,0x1FB0),(18,0x1FAC)):
        overrides[obj]=(game(a-2),game(a-1),game(a+1),game(a))
    scenery=paint(blank(),range(33),overrides=overrides,details=True)
    unshaded=paint(blank(),range(33),overrides=overrides)
    for y in range(168,176):scenery[y][24:136]=unshaded[y][24:136]
    expected=bytearray(height*160)
    for y in range(height):
        for x in range(160):
            cell=addr('vram')+(y//8)*20+x//8
            tile=backgrounds[(y//8)*20+x//8]
            if tile<128:
                if case=='title':
                    pair=mem[addr('ram_tiles')+tile*32+(y%8)*4+(x%8)//2]
                    expected[y*160+x]=mem[addr('palette')+pair+(x&1)]
                    continue
                expected[y*160+x]=mem[addr('palette')+(scenery[y][x] or 0)*2]
                continue
            pair=rom[syms['JoustUzeboxTileBankBg']+(tile&127)*32+(y%8)*4+(x%8)//2]
            expected[y*160+x]=mem[addr('palette')+pair+(x&1)]
    if case=='title':
        from PIL import Image
        logo=Image.open(ROOT/'assets_png/joust_title_textured.png')
        for y in range(32):
            for x in range(96):
                expected[(y+24)*160+x+32]=mem[addr('palette')+logo.getpixel((x,y))*2]
    if case!='title':
        # Compare the full side strips to independent MARIA object ordering,
        # not merely to whatever background cells the port chose to emit.
        for y in range(168,184):
            for x in (*range(32),*range(128,160)):
                expected[y*160+x]=mem[addr('palette')+2*(scenery[y][x] or 0)]
    underlay_drawn=underlay_hidden=feet_drawn=feet_hidden=0
    feet_tiles={rom[syms["JoustUzeboxTileBankRidersEggsRemap"]+i] for i in range(56,59)}
    commands=(build/f'{case}.raw.commands').read_bytes() if 'joust_native_object_plan' in syms else mem[addr('sprites'):addr('sprites')+4*mem[addr('joust_native_cell_count')]]
    assert len(commands)==4*mem[addr('joust_native_cell_count')],(case,len(commands),mem[addr('joust_native_cell_count')])
    # Packed score bytes occupy VRAM cells without referencing RAM tile slots.
    score_packed=mem[addr('vram')+21*20+9]>=240
    touched={i for i,tile in enumerate(backgrounds) if tile<128 and not (score_packed and 21*20+4<=i<21*20+16)}
    background_cells=len(touched)
    for cell in range(len(commands)//4):
        left,top,tile,flags=commands[cell*4:cell*4+4]
        bank=addr('sprites_tile_banks')+(flags>>6)*2
        source=int.from_bytes(mem[bank:bank+2],'little')
        rows=int.from_bytes(rom[syms['JoustNativeRowMaps']+(flags>>6)*2:syms['JoustNativeRowMaps']+(flags>>6)*2+2],'little')+(tile&63)*8
        for y in range(8):
            for x in range(8):
                dx,dy=(left+x)&255,top+y
                if dx>=160 or dy>=height:continue
                sx,sy=(7-x if flags&1 else x),y
                pair=rom[source+rom[rows+sy]*4+sx//2]
                color=(pair>>4 if sx&1 else pair&15)
                if color!=15:
                    if not (168<=dy<176 and 32<=dx<128):touched.add((dy//8)*20+dx//8)
                    # Special zero tint means flames beneath opaque scenery.
                    underlay=bool(flags&2) and tile>>6==0
                    spawn_feet=flags>>6==1 and (tile&63) in feet_tiles
                    if underlay or spawn_feet:
                        if expected[dy*160+dx]!=mem[addr('palette')]:
                            if spawn_feet:feet_hidden+=1
                            else:underlay_hidden+=1
                            continue
                        if spawn_feet:feet_drawn+=1
                        else:underlay_drawn+=1
                    tint=(0,12,3,13)[tile>>6] if flags&2 and not underlay else color
                    expected[dy*160+dx]=mem[addr('palette')+tint*2]
    if case=='maxpool':
        capacity=int(re.search(r'NATIVE_RAM_TILES (\d+)',(build/'video_config.h').read_text())[1])
        used=mem[addr('free_tile_index')]
        slots={mem[addr('vram')+i] for i in touched}
        assert used==capacity==len(touched),(case,'capture did not fill pool',used,capacity,len(touched))
        assert background_cells==0,(case,'capture must exercise the full pool with sprites',background_cells)
        assert slots==set(range(capacity)),(case,'missing or reused destination slots',sorted(slots))
        print(f'maxpool independent coverage: {len(touched)} distinct cells, {background_cells} background, {len(touched)-background_cells} additional sprite cells; all slots 0..{capacity-1} referenced')
    # The score band clips world sprites, including their transparent areas.
    for y in (range(168,176) if case!='title' else []):
        for x in range(32,128):
            expected[y*160+x]=score_pixel(mem,x,y)
    if case=='score':
        for y in range(168,176):
            for x in list(range(32))+list(range(128,160)):
                tile=mem[addr('vram')+21*20+x//8]
                pos=(syms['JoustUzeboxTileBankBg'] if tile&128 else addr('ram_tiles'))+(tile&127)*32+(y%8)*4+(x%8)//2
                pair=(rom if tile&128 else mem)[pos]
                expected[y*160+x]=mem[addr('palette')+pair+(x&1)]
    overlays=[]
    if case=='menu':
        # Independently stamp the expected overlay above all source sprites.
        overlays=[('PAUSED',7,9),('BACK',8,11),('QUIT',8,13),('@',6,13 if mem[addr('joust_title_option')]&128 else 11)]
    for word,left,top in overlays:
            for n,char in enumerate(word):
                index=1 if char=='@' else 0x37+ord(char)-ord('A') if 'A'<=char<='Z' else 0x21+ord(char)-ord('0') if char.isdigit() else 0
                tile=rom[syms['JoustUzeboxTileBankBgRemap']+index]
                for y in range(8):
                    for x in range(8):
                        pair=rom[syms['JoustUzeboxTileBankBg']+tile*32+y*4+x//2]
                        expected[(top*8+y)*160+(left+n)*8+x]=mem[addr('palette')+pair+(x&1)]
    for y in range(176,min(height,184)):
        for x in range(160):
            value=chat_pixel(mem,x,y)
            if value is not None:expected[y*160+x]=value
    wrong=sum(dac[(y+20)*2032+pixel_start+9*x]!=expected[y*160+x] for y in range(height) for x in range(160))
    print(f'{case} source-sprite reference: {wrong} mismatches in {height*160:,} pixels')
    if wrong:
        print('first pixel differences:',[(x,y,dac[(y+20)*2032+pixel_start+9*x],expected[y*160+x],backgrounds[(y//8)*20+x//8]) for y in range(height) for x in range(160) if dac[(y+20)*2032+pixel_start+9*x]!=expected[y*160+x]][:12])
    if case=='spawn':
        assert feet_drawn>0 and feet_hidden>0,(feet_drawn,feet_hidden)
        print(f'spawn feet layering: {feet_drawn} pixels visible, {feet_hidden} covered by scenery')
    if case=='hazards':
        print(f'flame layering: {underlay_drawn} pixels visible, {underlay_hidden} covered by scenery')
    errors+=wrong
    palette=[((color&7)*255//7,((color>>3)&7)*255//7,((color>>6)&3)*255//3) for color in range(256)]
    pixels=[[dac[(y+20)*2032+pixel_start+9*x] for x in range(160)] for y in range(height)]
    write_indexed_png(build/f'{case}_preview.png',scale_pixels(pixels,3),palette)
raise SystemExit(bool(errors or any(results)))


