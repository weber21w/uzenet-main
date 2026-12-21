"""Run an isolated CUzeBox instance and exercise its localhost automation API."""
import argparse
import json
import os
from pathlib import Path
from io import BytesIO
import socket
import struct
import subprocess
import time
from tempfile import TemporaryDirectory
from PIL import Image
from paths import emulator_command, output, program

ROOT = Path(__file__).resolve().parents[1]


def compare_picture(path, record, sprite):
    """Sample pixel centers from CUzeBox's 624-cycle-mapped raw picture.

    This checks the real full-kernel output, including sprite compositing. The
    capture is 640x280; Mode 14 starts at row 41 with an eight-pixel left border.
    """
    source = Image.open(path).convert('RGB')
    actual = Image.new('RGB', (160,144))
    palette = record[12:28]
    tiles = record[388:388+record[6]*32]
    sx, sy, first, flags = sprite
    mismatches = 0
    for y in range(144):
        for x in range(160):
            tile = record[28+(y//8)*20+x//8]
            packed = tiles[tile*32+(y%8)*4+(x%8)//2]
            color = (packed >> (0 if x%2 else 4)) & 15
            if sx <= x < sx+16 and sy <= y < sy+16:
                px, py = x-sx, y-sy
                if flags & 1: px = 15-px
                if flags & 2: py = 15-py
                tile = first+(py//8)*2+px//8
                packed = tiles[tile*32+(py%8)*4+(px%8)//2]
                overlay = (packed >> (0 if px%2 else 4)) & 15
                if overlay: color = overlay
            dac = palette[color]
            expected = ((dac&7)*255//7, ((dac>>3)&7)*255//7, (dac>>6)*85)
            pixel = source.getpixel((8+int((x+.5)*624/160),41+y))
            actual.putpixel((x,y),pixel)
            mismatches += pixel != expected
    actual.resize((640,576), Image.Resampling.NEAREST).save(path.with_suffix('.png'))
    if mismatches:
        raise AssertionError(f'{path.name}: {mismatches}/23040 pixels differ from expected room and sprite')
    return 160*144

def pad8_mask(mask,nes=False):
    """Translate existing logical test actions to the eight physical buttons."""
    directions=mask&240
    if mask&3072:
        if mask&8:raw=directions|12  # Connected Start+Select enables keyboard.
        else:raw=directions|4|((mask>>10)&3)
    elif mask&512:raw=directions|(24 if mask&8 else 9)
    elif mask&2:raw=directions|10
    else:raw=(mask&253)|(2 if mask&256 else 0)
    if nes:raw=(raw&252)|((raw&1)<<1)|((raw&2)>>1)
    return raw

class Api:
    def __init__(self, port, pad8=False):
        self.pad8=pad8
        self.pad8_nes=pad8 and '#define LA_PAD8_NES 1' in (ROOT/'default/combat/options.h').read_text()
        self.sock = socket.create_connection(('127.0.0.1', port), timeout=2)
        self.sock.settimeout(10)
        self.stream = self.sock.makefile('rb')
        try:
            self.hello = json.loads(self.stream.readline())
        except Exception:
            self.close()
            raise
    def close(self):
        self.stream.close()
        self.sock.close()
    def command(self, text):
        if self.pad8 and text.startswith('SET_INPUT '):
            parts=text.split();parts[2]=str(pad8_mask(int(parts[2]),self.pad8_nes));text=' '.join(parts)
        self.sock.sendall((text+'\n').encode())
        result = json.loads(self.stream.readline())
        if not result.get('ok'):
            raise RuntimeError(f'{text}: {result}')
        return result
    def frames(self, count):
        self.command(f'RUN_FRAMES {count}')
        end = time.monotonic()+40
        while time.monotonic()<end:
            state = self.command('GET_STATE')
            if state['paused'] and not state['run_frames_remaining']:
                return state
            time.sleep(.05)
        raise TimeoutError('RUN_FRAMES')
    def wait_adventure(self, symbols):
        for _ in range(60):
            self.frames(20)
            error = self.memory('SRAM', symbols['live_error'], 1)[0]
            if error:
                raise AssertionError(f'Adventure boot failed with live_error={error}')
            if self.memory('SRAM', symbols['live_enabled'], 1)[0]:
                return
        raise TimeoutError('Adventure boot did not reach the title')

    def memory(self, region, address, size):
        result = bytearray()
        while len(result) < size:
            part = self.command(f'READ_MEM {region} {address+len(result)} {min(256,size-len(result))}')
            if not part['values']:
                raise RuntimeError('Empty memory read')
            result.extend(part['values'])
        return bytes(result)
    def screenshot(self, path):
        if os.name != 'nt':
            # Linux CUzeBox exposes a cycle capture. Normalize it to the
            # 640x280 geometry used by the pixel oracles.
            self.command('SCREENSHOT_SETTINGS PRESET RAW')
        info = self.command('SCREENSHOT_CAPTURE')
        data = bytearray()
        while len(data) < info['size']:
            part = self.command(f'SCREENSHOT_READ {len(data)} 4096')
            if not part['values']:
                raise RuntimeError('Empty screenshot read')
            data.extend(part['values'])
        self.command('SCREENSHOT_CLEAR')
        capture = info.get('capture', {})
        if capture.get('cycle_exact_x') and capture['requested_y_scale'] == 1:
            with Image.open(BytesIO(data)) as raw:
                view = Image.new('RGB', (640, 280))
                view.paste(raw.convert('RGB').resize((624, raw.height), Image.Resampling.NEAREST),
                           (8, capture['source_row_first'] + 1))
                view.save(path)
            return dict(path=str(path), width=640, height=280)
        path.write_bytes(data)
        return dict(path=str(path), width=info['width'], height=info['height'])


def check_ladx(api, out):
    symbols = {v[2]:int(v[0],16)&4095 for line in (out/'LinksAwakening.sym').read_text().splitlines()
               if len(v:=line.split()) == 3 and v[0].startswith('0080')}
    def read(name, size=1):
        return api.memory('SRAM', symbols[name], size)
    def require(condition, message):
        if not condition:
            raise AssertionError(message)
    def press(mask, frames=2):
        api.command(f'SET_INPUT 0 {mask} {frames}')
        api.frames(frames+4)
        for _ in range(30):
            if read('ladx_ready') == b'\x01':
                break
            require(read('ladx_storage_status') == b'\x01', 'Room loading failed')
            api.frames(1)
        require(read('ladx_ready') == b'\x01', 'Room loading timed out')
    # Probe only unused stack space below the paused CPU's SP. The top 256
    # bytes alias SRAM indices 0..255 in CUzeBox, so leave that area alone.
    guard_start = symbols['__bss_end']
    guard_end = min(4096, api.command('READ_REGS')['sp']-64)
    require(guard_end-guard_start >= 128, 'Insufficient unused stack space for guard')
    for address in range(guard_start,guard_end,64):
        values = ' '.join(['165']*min(64,guard_end-address))
        api.command(f'WRITE_MEM SRAM {address} {values}')
    pack = (out/'LADX.DAT').read_bytes()
    require(read('ladx_ready') == b'\x01', 'Room failed to become ready')
    require(read('ladx_storage_status') == b'\x01', 'SD/SPI cache initialization failed')
    require(read('ladx_spiram_banks') == b'\x02', 'Expected 128 KiB SPI RAM')
    require(api.memory('SPIRAM', 0, len(pack)) == pack, 'SPI RAM differs from SD asset pack')
    bg_pack = (out/'LADXBG.DAT').read_bytes()
    require(read('ladx_spi_bg_ready') == b'\x01', 'Four-orientation BG bank not ready')
    require(api.memory('SPIRAM', 16384, len(bg_pack)) == bg_pack,
            'Four-orientation SPI background bank differs from SD')
    initial = read('sprites', 4)
    require(initial[:2] == bytes([72,88]), f'Unexpected initial sprite: {list(initial)}')
    require(initial[2:] == bytes([pack[7],40]), f'Unexpected sprite source/flags: {list(initial)}')
    sprite_cache = {name:read(name)[0] for name in ('sprites_on','user_ram_tiles_c','free_tile_index')}
    require(sprite_cache['free_tile_index'] > sprite_cache['user_ram_tiles_c'],
            f'Sprite compositor produced no tiles: {sprite_cache}')
    press(128, 10)
    moved = read('sprites', 4)
    require(moved[0] == initial[0]+10 and moved[1] == initial[1], 'Right movement failed')
    press(1)
    require(read('sprites',4)[3] != moved[3], 'Sprite flip failed')
    press(8)
    require(read('sprites',2) == initial[:2], 'Start reset failed')
    rooms = []
    verified_pixels = 0
    # Crossing both tile axes exercises the nine-tile temporary cache budget.
    press(128, 1)
    press(32, 1)
    require(read('sprites',2) == bytes([73,89]), 'Unaligned sprite positioning failed')
    api.screenshot(out/'emulator_unaligned.bmp')
    verified_pixels += compare_picture(out/'emulator_unaligned.bmp',pack[:4096],read('sprites',4))
    require(read('free_tile_index')[0] <= 60, 'Sprite cache overflow')
    press(8)
    for index, room in enumerate((0xA2,0xA3,0xB2,0xA2)):
        if index:
            press(256)
        require(read('ladx_ready') == b'\x01' and read('ladx_room')[0] == room,
                f'Room transition to {room:02X} failed')
        # Ready means the room data is installed. Capture only after a complete
        # subsequent scanout; the SPI validation can shift the loading frame.
        api.frames(2)
        record = pack[(index%3)*4096:(index%3+1)*4096]
        tile_bytes = struct.unpack_from('<H', bg_pack, 8)[0]
        bg_tiles = bg_pack[16:16+tile_bytes]
        refs = struct.unpack_from('<360H', bg_pack, 16+tile_bytes+(index%3)*720)
        bg_attrs = bg_pack[16+tile_bytes+2160+(index%3)*360:16+tile_bytes+2160+(index%3+1)*360]
        expected_sum = (sum(bg_attrs)+sum(sum(bg_tiles[r:r+16]) for r in refs)) & 65535
        require(int.from_bytes(read('ladx_bg_room_checksum',2),'little') == expected_sum,
                'Runtime four-orientation tile/map reads disagree with exported bank')
        require(read('sprites',4)[2] == record[7], 'Sprite uses the wrong resident tile range')
        require(read('ram_tiles',record[6]*32) == record[388:388+record[6]*32],
                f'Resident tiles corrupted in room {room:02X}')
        api.screenshot(out/f'emulator_{room:02X}.bmp')
        verified_pixels += compare_picture(out/f'emulator_{room:02X}.bmp',record,read('sprites',4))
        rooms.append(f'{room:02X}')
    def position(x,y):
        api.command(f'WRITE_MEM SRAM {symbols["sprites"]} {x} {y}')
        api.frames(2)
    def expect(room,x,y):
        actual=(read('ladx_room')[0],*read('sprites',2))
        require(actual==(room,x,y),f'Collision/transition: expected {(room,x,y)}, got {actual}')
        require(read('ladx_ready')==b'\x01','Transition not ready')
    # Source-anchored wall coordinates: fence at X=32..47/128..143,
    # house above the spawn, and a one-object-wide opening at X=80..95.
    position(72,88); press(64,60); expect(0xA2,45,88)
    position(72,88); press(128,60); expect(0xA2,115,88)
    position(72,88); press(16,60); expect(0xA2,72,88)
    position(72,88); press(32,60); expect(0xA2,72,96)
    position(72,88); press(64|32,60); expect(0xA2,45,96)
    position(80,112); press(32,8); expect(0xA2,80,120)
    position(80,128); press(32,1); expect(0xB2,80,16)
    press(16,1); expect(0xA2,80,128)
    position(144,120); press(128,1); expect(0xA3,0,120)
    press(64,1); expect(0xA2,144,120)
    press(256); expect(0xA3,72,120)
    position(19,48); press(128,60); expect(0xA3,19,48) # bushes
    position(144,120); press(128,10); expect(0xA3,144,120) # unloaded neighbor
    press(256); expect(0xB2,72,88)
    position(80,48); press(32,60); expect(0xB2,80,48) # rocky cave
    press(256); expect(0xA2,72,88)
    guard = api.memory('SRAM',guard_start,guard_end-guard_start)
    untouched = next((i for i,value in enumerate(guard) if value!=165),len(guard))
    require(untouched >= 128, f'Stack approached static SRAM too closely: {untouched} guard bytes')
    return dict(spi_bytes_verified=len(pack)+len(bg_pack), spiram_bytes=131072, rooms=rooms,
                movement_pixels=moved[0]-initial[0], flip=True, reset=True, sprite_cache=sprite_cache,
                rendered_pixels_verified=verified_pixels, collision_cases=9, edge_transitions=4,
                stack_guard_checked_bytes=len(guard), stack_guard_untouched_bytes=untouched)

def main(profile, port, rom=None, branch='all'):
    out = output(profile)
    out.mkdir(parents=True, exist_ok=True)
    launch_rom=rom or out/f'{program(profile)}.uze'
    sdroot=out
    fixture=None
    if profile=='combat' and rom is None:
        # Exercise the distributed ROM on an otherwise empty virtual SD card.
        import shutil
        fixture=TemporaryDirectory(prefix='ladx-combat-')
        sdroot=Path(fixture.name)
        diagnostic = '#define COMBAT_DIAGNOSTIC 1' in (out/'options.h').read_text()
        source = out if diagnostic else ROOT/'default'
        launch_rom = Path(shutil.copy2(source/'LINKAWAK.UZE',sdroot))
        (sdroot/'eeprom.bin').write_bytes(bytes([255])*2048)
    # Old fixed development ports may belong to another emulator. Ask Windows
    # for an available port; never send commands to a silently shifted listener.
    with socket.socket() as probe:
        probe.bind(('127.0.0.1', port or 0))
        port = probe.getsockname()[1]
    config=sdroot/'config.cfg'
    saved_config=config.read_bytes() if config.exists() else None
    config.write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
    startup = None
    if os.name == 'nt':
        startup = subprocess.STARTUPINFO()
        startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
        startup.wShowWindow = 0
    log = open(out / 'emulator.log', 'w')
    proc = subprocess.Popen(emulator_command(launch_rom),
                            cwd=sdroot, startupinfo=startup, stdout=log, stderr=log)
    api = None
    report = dict(passed=False, port=port,branch=branch)
    try:
        end = time.monotonic()+30
        api = None
        last_error = None
        while time.monotonic()<end:
            try:
                from test_scanout import symbols
                api = Api(port,pad8=profile=='combat' and 'ReadButtons8' in symbols(profile))
                break
            except (OSError, ValueError) as exc:
                last_error = repr(exc)
                if proc.poll() is not None:
                    raise RuntimeError(f'Emulator exited: {proc.returncode}')
                time.sleep(.2)
        if api is None:
            raise RuntimeError('Emulator API unavailable on configured port: ' + str(last_error))
        report.update(hello=api.hello, rom=api.command('GET_ROM_INFO'))
        expected = launch_rom.resolve()
        if Path(report['rom']['path']).resolve() != expected:
            raise RuntimeError('API listener belongs to a different ROM')
        api.command('LOAD_ROM WAIT ' + expected.as_posix())
        report['state'] = api.frames(180)
        if profile=='combat':
            from test_scanout import symbols
            api.wait_adventure(symbols('combat'))
        if profile == 'ladx' and rom is None:
            report['checks'] = check_ladx(api, out)
        if profile == 'hybrid' and rom is None:
            from check_hybrid import check_hybrid
            report['checks'] = check_hybrid(api,out)
        if profile == 'foundation' and rom is None:
            from test_scanout import symbols
            sym=symbols(profile)
            assert api.memory('SRAM',sym['foundation_ready'],1)==b'\x01'
            assert api.memory('SRAM',sym['foundation_world_check'],1)==b'\x01'
            phases=[];samples=[]
            for _ in range(8):
                api.frames(1)
                phases.append(api.memory('SRAM',sym['GbPulses'],2).hex())
                samples.append(api.memory('SRAM',sym['GbLastSample'],1)[0])
            assert len(set(phases))>1, 'Mixer phases did not advance'
            assert len(set(samples))>1, 'Mixer output did not vary'
            report['checks']=dict(world_missing_slot=True,oscillator_phases=phases,samples=samples)
        if profile=='music' and rom is None:
            from check_music_emulator import check
            report['checks']=check(api,out)
        if profile=='tilebench' and rom is None:
            from check_tilebench import check
            report['checks']=check(api,out)
        if profile=='sprites' and rom is None:
            from check_sprites import check
            report['checks']=check(api,out)
        if profile=='combat' and rom is None:
            from check_intro import check as check_intro
            if branch not in ('east','diagnostic','pickups','crowded'):report['intro']=check_intro(api,out)
            from check_opening import check as check_opening
            if branch not in ('east','title','actions','diagnostic','pickups','crowded'):report['opening']=check_opening(api,out)
            if branch in ('pickups','crowded'):
                from test_scanout import symbols
                sy=symbols('combat')
                for n in ('created','opening_done','shields','swords'):
                    api.command(f'WRITE_MEM SRAM {sy[n]} 1')
                api.command('SET_INPUT 0 8 2');api.frames(150)
                api.command('SET_INPUT 0 256 2');api.frames(180)
                api.command(f'WRITE_MEM SRAM {sy["actors"]} 72 95')
                api.command('SET_INPUT 0 32 2');api.frames(180)
                if branch=='pickups':
                    from check_pickups import check as check_pickups
                    report['pickups']=check_pickups(api,out)
                    from check_library import check as check_library
                    report['library']=check_library(api,out)
                else:
                    nav=(out/'NAV.DAT').read_bytes()
                    entry_y=16*next(i for i in range(8) if nav[0x71*5]&(1<<i))
                    api.command(f'WRITE_MEM SRAM {sy["world_room"]} 112')
                    api.command(f'WRITE_MEM SRAM {sy["actors"]} 144 {entry_y} 3 6 0 0')
                    api.command(f'WRITE_MEM SRAM {sy["physics"]} '+' '.join(['0']*80))
                    api.command('SET_INPUT 0 128 2');api.frames(180)
                    from check_east import check as check_east
                    report['crowded']=check_east(api,out)
                    from check_sfx import check as check_sfx
                    report['sfx']=check_sfx(api,out,minimum_events=0)
            if branch=='actions':
                from check_actions import check as check_actions
                report['actions']=check_actions(api,out)
                from check_pickups import check as check_pickups
                report['pickups']=check_pickups(api,out)
            from check_entrances import check as check_entrances
            if branch in ('all','entrances'):report['entrances']=check_entrances(api,out)
            from check_coast import check as check_coast
            if branch in ('all','coast'):report['coast']=check_coast(api,out)
            from check_forest import check as check_forest
            if branch in ('all','forest'):report['forest']=check_forest(api,out)
            if branch=='east':
                from check_east_entry import check as check_east_entry
                report['forest']=check_east_entry(api,out)
            from check_field import check as check_field
            if branch in ('all','field'):report['field']=check_field(api,out)
            if branch not in ('title','actions','pickups','crowded','opening'):
                from check_sfx import check as check_sfx
                if branch!='diagnostic':report['sfx']=check_sfx(api,out)
                else:
                    api.command('SET_INPUT 0 8 2');api.frames(150)
                    api.command('SET_INPUT 0 12 2');api.frames(150)
                if 'combat_prepare_begin' in symbols('combat'):
                    from check_combat import check
                    report['checks']=check(api,out)
        report['screenshot'] = api.screenshot(out / 'emulator.bmp')
        report['passed'] = True
        print(json.dumps(report, indent=2), flush=True)
        api.command('QUIT')
    except Exception as exc:
        report['error'] = repr(exc)
        raise
    finally:
        (out / 'emulator-test.json').write_text(json.dumps(report, indent=2)+'\n')
        if api is not None:
            api.close()
        if proc.poll() is None:
            proc.terminate()
        proc.wait(timeout=10)
        log.close()
        if saved_config is None: config.unlink(missing_ok=True)
        else: config.write_bytes(saved_config)
        if fixture is not None: fixture.cleanup()

if __name__ == '__main__':
    p=argparse.ArgumentParser()
    p.add_argument('profile', choices=['m14test','ladx','hybrid','tilebench','sprites','combat','foundation','music'])
    p.add_argument('--port', type=int, default=0, help='0 selects an available ephemeral port')
    p.add_argument('--rom', type=Path)
    p.add_argument('--branch',choices=['all','opening','field','forest','entrances','east','coast','title','actions','diagnostic','pickups','crowded'],default='all',help='Combat: select a branch regression, or title for menu-only checks')
    args=p.parse_args()
    main(args.profile,args.port,args.rom,args.branch)

