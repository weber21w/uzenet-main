"""Run the actual AVR kernel in CUzeBox, including crowded semantic views."""
import argparse, subprocess, re
from pathlib import Path
from rip_7800_gfx import write_indexed_png, scale_pixels
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--emulator',type=Path,required=True)
p.add_argument('--build-dir',type=Path,default=ROOT/'default/native')
p.add_argument('--capture-field',type=int,default=120,help='Field to capture for independent DAC/source-pixel comparison')
p.add_argument('--allow-deferred-birds',action='store_true',help='Record reduced bird visibility in the networking SRAM profile instead of requiring all ten')
p.add_argument('--require-cadence','--require-60fps',dest='require_60fps',action='store_true',help='Require alternating logic/blit fields with stable 60 Hz video')
p.add_argument('--cases',nargs='+',default=['normal','crowded','dense','offsets','large','battle','landing','hazards','tenbirds','groundbirds','spawn','menu','priority'],choices=['normal','crowded','dense','offsets','large','battle','landing','hazards','tenbirds','groundbirds','spawn','menu','priority'])
args=p.parse_args()
build=args.build_dir.resolve();emulator=args.emulator.resolve()
syms={line.split()[2]:int(line.split()[0],16) for line in subprocess.check_output(['avr-nm','-n',str(build/'JOUST78.elf')],text=True).splitlines() if len(line.split())==3}
items={'END':'_end','RAM':'ram','BUSY':'joust_native_compositor_busy','STAGE':'joust_native_prepare_stage','VIEW_PC':'joust_native_build_view','FRAME_PC':'joust_native_tick','FREE':'free_tile_index','SPRITE':'i','CELLS':'joust_native_cell_count','SPRITES':'sprites','BANKS':'sprites_tile_banks','VRAM':'vram','PALETTE':'palette','TILES':'ram_tiles','BG':'JoustUzeboxTileBankBg'}
items.update({'BLITS':'joust_native_blit_count','REJECTED':'joust_native_rejected','BIRDS':'joust_native_admitted_birds','PLANNED':'joust_native_planned_tiles'})
items.update({'MENU':'joust_frontend_mode','OPTION':'joust_title_option'})
(build/'native_symbols.h').write_text(''.join(f'#define NATIVE_{k} 0x{syms[v]&0xffff:x}u\n' for k,v in items.items()))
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
cmd=['gcc','-std=gnu17','-O2','-ffunction-sections','-fdata-sections','-DHEADLESS=1','-DFLAG_NOCONSOLE=1','-DFLAG_SELFCONT=1','-DENABLE_ESP=1','-DENABLE_DEBUGGER=1','-DENABLE_MEMORY_TRACE=1',f'-I{inc.parent}',f'-I{emulator}',f'-I{build}',f'-I{ROOT / "include"}',str(ROOT/'tests/native_video_headless.c'),*[str(emulator/s) for s in sources],'-Wl,--gc-sections','-o',str(build/'video_check')]
subprocess.run(cmd,check=True)
subprocess.run(['gcc','-std=c99','-O2',f'-I{ROOT.parents[1] / "kernel/videoMode13"}',str(ROOT/'tests/native_blit_test.c'),'-o',str(build/'blit_check')],check=True)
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
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-std=gnu99','-DJOUST_NATIVE_VIDEO=1',f'-I{ROOT/"include"}',f'-I{ROOT/"generated"}',f'-I{ROOT.parents[1]/"kernel/videoMode13"}',str(ROOT/'tests/native_text_test.c'),'-Wl,--defsym=__stack=_end+258','-o',str(font_elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(font_elf),str(font_hex)],check=True)
font_symbols={line.split()[2]:int(line.split()[0],16) for line in subprocess.check_output(['avr-nm','-n',str(font_elf)],text=True).splitlines() if len(line.split())==3}
subprocess.run([str(build/'video_check'),str(font_hex),str(font_symbols['font_result']),'font'],check=True)
results=[]
for case in args.cases:
    fields=1320 if case=='groundbirds' else 800 if case=='tenbirds' else 300
    result=subprocess.run([str(build/'video_check'),str(build/'JOUST78.hex'),str(build/f'{case}.raw'),case,'60fps' if args.require_60fps else 'cadence',str(fields),'deferred' if args.allow_deferred_birds else 'strict',str(args.capture_field)],capture_output=True,text=True)
    print(result.stdout,end='');print(result.stderr,end='')
    (build/f'{case}_video_check.txt').write_text(result.stdout+result.stderr)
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
height=int((build/'video_config.h').read_text().splitlines()[0].split()[2].rstrip('u'))
for y in range(height):
    for x in range(160):
        tile=sram[(syms['vram']&0xffff)+(y//8)*20+x//8]
        addr=(syms['JoustUzeboxTileBankBg'] if tile&128 else syms['ram_tiles']&0xffff)+(tile&127)*32+(y%8)*4+(x%8)//2
        pair=(rom if tile&128 else sram)[addr]
        expected=sram[(syms['palette']&0xffff)+pair+(x&1)]
        errors+=any(raw[(y+20)*2032+299+9*x+phase]!=expected for phase in range(9))
print(f'AVR DAC: {errors} mismatches in {height*160:,} visible pixels')

# Independently redraw the captured source commands over their flash backgrounds.
# Comparing to RAM pixels alone would miss a compositor that drew wrong pixels.
for case in args.cases:
    mem=(build/f'{case}.raw.sram').read_bytes();dac=(build/f'{case}.raw').read_bytes()
    addr=lambda name:syms[name]&0xffff
    backgrounds=(build/f'{case}.raw.bg').read_bytes()
    # Background patches are checked against the ROM display objects, rather
    # than trusting the patched RAM pixels or the native patch recipes.
    from joust_rom_graphics import paint,blank
    regions=[tuple(int(v,0) for v in row) for row in re.findall(r'X\((0x[\dA-F]+)u, (0x[\dA-F]+)u, (\d+)u\)',(ROOT/'include/joust7800_ram_layout.h').read_text())]
    def game(a):
        return next(mem[addr('ram')+offset+a-base] for base,length,offset in regions if base<=a<base+length)
    overrides={11:(0,0x18,game(0x1F5B)),12:(0,0x18,game(0x1F57))}
    for obj,a in ((14,0x1F60),(9,0x1C8A),(5,0x1C34),(3,0x1A71)):
        if game(a+1) in (0x5C,0x7C,0x9C):
            from joust_rom_graphics import asm_table
            overrides[obj]=(game(a),game(a+1),asm_table('BackgroundSpriteXCoordLUT',33)[obj])
    scenery=paint(blank(),range(33),overrides=overrides)
    expected=bytearray(height*160)
    for y in range(height):
        for x in range(160):
            cell=addr('vram')+(y//8)*20+x//8
            tile=backgrounds[(y//8)*20+x//8]
            if tile<128:
                expected[y*160+x]=mem[addr('palette')+(scenery[y][x] or 0)*2]
                continue
            pair=rom[syms['JoustUzeboxTileBankBg']+(tile&127)*32+(y%8)*4+(x%8)//2]
            expected[y*160+x]=mem[addr('palette')+pair+(x&1)]
    underlay_drawn=underlay_hidden=0
    for cell in range(mem[addr('joust_native_cell_count')]):
        entry=addr('sprites')+cell*4
        left,top,tile,flags=mem[entry:entry+4]
        bank=addr('sprites_tile_banks')+(flags>>6)*2
        source=int.from_bytes(mem[bank:bank+2],'little')+(tile&63)*32
        for y in range(8):
            for x in range(8):
                dx,dy=(left+x)&255,top+y
                if dx>=160 or dy>=height:continue
                sx,sy=(7-x if flags&1 else x),y
                pair=rom[source+sy*4+sx//2]
                color=(pair>>4 if sx&1 else pair&15)
                if color!=15:
                    # Special zero tint means flames beneath opaque scenery.
                    underlay=bool(flags&2) and tile>>6==0
                    if underlay:
                        if expected[dy*160+dx]!=mem[addr('palette')]:
                            underlay_hidden+=1
                            continue
                        underlay_drawn+=1
                    tint=(0,12,3,13)[tile>>6] if flags&2 and not underlay else color
                    expected[dy*160+dx]=mem[addr('palette')+tint*2]
    # The score band clips world sprites, including their transparent areas.
    for y in range(168,176):
        for x in range(16,144):
            tile=backgrounds[21*20+x//8]
            if tile<128:raise SystemExit('HUD background unexpectedly uses a RAM tile')
            pair=rom[syms['JoustUzeboxTileBankBg']+(tile&127)*32+(y%8)*4+(x%8)//2]
            expected[y*160+x]=mem[addr('palette')+pair+(x&1)]
    if case=='menu':
        # Independently stamp the expected overlay above all source sprites.
        for word,left,top in [('PAUSED',7,9),('BACK',8,11),('QUIT',8,13),('@',6,13 if mem[addr('joust_title_option')]&128 else 11)]:
            for n,char in enumerate(word):
                tile=rom[syms['JoustUzeboxTileBankBgRemap']+(1 if char=='@' else 0x37+ord(char)-ord('A'))]
                for y in range(8):
                    for x in range(8):
                        pair=rom[syms['JoustUzeboxTileBankBg']+tile*32+y*4+x//2]
                        expected[(top*8+y)*160+(left+n)*8+x]=mem[addr('palette')+pair+(x&1)]
    wrong=sum(dac[(y+20)*2032+299+9*x]!=expected[y*160+x] for y in range(height) for x in range(160))
    print(f'{case} source-sprite reference: {wrong} mismatches in {height*160:,} pixels')
    if wrong:
        print('first pixel differences:',[(x,y,dac[(y+20)*2032+299+9*x],expected[y*160+x],backgrounds[(y//8)*20+x//8]) for y in range(height) for x in range(160) if dac[(y+20)*2032+299+9*x]!=expected[y*160+x]][:12])
    if case=='hazards':
        print(f'flame layering: {underlay_drawn} pixels visible, {underlay_hidden} covered by scenery')
    errors+=wrong
    palette=[((color&7)*255//7,((color>>3)&7)*255//7,((color>>6)&3)*255//3) for color in range(256)]
    pixels=[[dac[(y+20)*2032+299+9*x] for x in range(160)] for y in range(height)]
    write_indexed_png(build/f'{case}_preview.png',scale_pixels(pixels,3),palette)
raise SystemExit(bool(errors or any(results)))
