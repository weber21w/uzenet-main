"""Measure the unmodified AVR release ROM with CUzeBox execution breakpoints.

Pauses consume no guest cycles. State injection is confined to emulator SRAM;
the game code, kernel, register file and timer registers are never modified.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import socket
import struct
import subprocess
import sys
import time

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('emulator', type=Path)
parser.add_argument('--samples', type=int, default=64)
parser.add_argument('--natural', type=int, default=300)
parser.add_argument('--case', choices=['natural','six_actors','hud_changes','overlays_and_hud','bonus','rebuild'])
parser.add_argument('--pcm-events', action='store_true', help='Retrigger a cat PCM sound on every synthetic sample.')
parser.add_argument('--sample-index', type=int, action='append', help='Measure only these synthetic sample indices.')
parser.add_argument('--four-cat-render-test', action='store_true', help='Legacy alias for --players 4.')
parser.add_argument('--players',type=int,choices=[2,4],default=2)
parser.add_argument('--humans',type=int,choices=[1,2,4],default=4,help='Human mask for synthetic fixtures; remaining cats use real bot logic.')
parser.add_argument('--online-check',action='store_true',help='Inject a held four-seat online grant with CHECK due; measures the real checksum/transport foreground path without an ESP.')
parser.add_argument('--dropin-check',action='store_true',help='Measure the drop-in adapter with bot ownership and a due checksum.')
parser.add_argument('--two-owned',action='store_true',help='Drop-in fixture with two owned cats on the same draw parity.')
parser.add_argument('--prediction',action='store_true',help='Exercise maximum local display replay alongside the online CHECK fixture.')
parser.add_argument('--prediction-grounded',action='store_true',help='Exercise repeated floor/skid preview motion instead of airborne preview.')
parser.add_argument('--smoothing',action='store_true',help='Exercise correction detection/decay on the final platform and its geometry checks.')
parser.add_argument('--both-parities', action='store_true', help='Test each synthetic sample with both even/odd draw priorities.')
parser.add_argument('--rom-dir', type=Path, default=ROOT/'default')
parser.add_argument('--output', type=Path, default=ROOT/'build/frame-timing')
parser.add_argument('--allow-misses', action='store_true', help='Record a known slow baseline without failing.')
args = parser.parse_args()
if args.four_cat_render_test:
    args.players=4
rom_dir = args.rom_dir.resolve()
exe = args.emulator.resolve()
sys.path.insert(0, str(exe.parent / 'tools'))
from cuzebox_api import CUzeBoxApi

listing = (rom_dir / 'KittyBros.lss').read_text()
rom_hash = hashlib.sha256((rom_dir/'KittyBros.uze').read_bytes()).hexdigest()
main = re.search(r'^[0-9a-f]+ <main>:\n(.*?)(?=^[0-9a-f]+ <)', listing, re.M | re.S)[1]
instructions = list(re.finditer(r'^\s*([0-9a-f]+):\s+(?:[0-9a-f]{2} )+\s*(.*)$', main, re.M))
wait = next(i for i, m in enumerate(instructions) if '<WaitVsync>' in m[2])
START = int(instructions[wait + 1][1], 16) // 2
render = [m for m in instructions if '<renderFrame>' in m[2]][-1]
RENDER = int(render[1], 16) // 2
tails = {int(m[1], 16) // 2 for m in re.finditer(r'(?:rjmp|jmp).*?; 0x([0-9a-f]+) <main\+', main[render.start():])
         if int(m[1], 16) < START * 2}
assert len(tails) == 1, tails
END = tails.pop()
SCANOUT = int(re.search(r'^([0-9a-f]+) <sub_video_mode13>:', listing, re.M)[1], 16) // 2
output = args.output.resolve()
output.mkdir(parents=True, exist_ok=True)
(output / 'config.cfg').write_text('ApiServer=0\nApiServerPort=7431\nFrameRateLimiter=0\nResidentBootloader=0\n')
with socket.socket() as probe:
    probe.bind(('127.0.0.1', 0))
    port = probe.getsockname()[1]
process = subprocess.Popen([str(exe), '--headless', '--paused', '--api-port', str(port)], cwd=output,
    env=dict(os.environ, SDL_VIDEODRIVER='invalid-headless-test', SDL_AUDIODRIVER='invalid-headless-test'),
    stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
    creationflags=subprocess.CREATE_NO_WINDOW if os.name == 'nt' else 0)
client = CUzeBoxApi(port=port)
symbols = {}
records = []
pending_writes = []

def flush():
    if pending_writes:
        for offset in range(0, len(pending_writes), 4):
            group = pending_writes[offset:offset+4]
            client.sock.sendall(('\n'.join(group)+'\n').encode())
            for text in group:
                result = client._recv_json()
                assert result.get('ok'), (text, result)
        pending_writes.clear()

def cmd(text):
    flush()
    result = client.command(text)
    assert result.get('ok'), (text, result)
    return result

def run_to(pc):
    cmd(f'RUN_TO {pc}')
    deadline = time.monotonic() + 10
    while time.monotonic() < deadline:
        if cmd('GET_STATE')['paused']:
            registers = cmd('READ_REGS')
            # CUzeBox's internal PC can retain wrapped high bits after RJMP.
            # Instruction fetch and execute breakpoints use its low 15 bits.
            registers['pc_raw'] = registers['pc']
            registers['pc'] &= 0x7fff
            return registers
        time.sleep(.001)
    raise RuntimeError(f'Breakpoint timeout: {pc:x}')

def address(name):
    if name not in symbols:
        symbols[name] = cmd(f'READ_SYMBOL {name}')['addr']
    return symbols[name]

def read(name, size=1):
    return bytes(cmd(f'READ_MEM SRAM {address(name)} {size}')['values'])

def write(name, data):
    if isinstance(data, int):
        data = bytes([data])
    pending_writes.append(f'WRITE_MEM SRAM {address(name)} ' + ' '.join(map(str, data)))

def word(name, value):
    write(name, struct.pack('<H', value))

def body(x, y, vx=16, grounded=0):
    return struct.pack('<hhhhB', x * 16, y * 16, vx, 0, grounded)

def cat(x, y, vx, score=0, respawn=0):
    data = bytearray(28)
    data[:9] = body(x, y, vx)
    struct.pack_into('<I', data, 9, score)
    data[13] = 3
    data[23] = respawn
    return data

def enemy(x, y, flip, kind):
    data = bytearray(22)
    data[:9] = body(x, y, -16 if flip & 1 else 16)
    struct.pack_into('<H', data, 9, 400 if flip & 2 else 0)
    data[11] = 255 if flip & 1 else 1
    data[12] = 1
    data[13] = kind
    return data

def prepare(name, i):
    if args.both_parities:
        i//=2
    dx, dy, flip = i % 8, i // 8 % 8, i // 64 % 4
    score = 999999 - i * 800 if name in ('hud_changes', 'overlays_and_hud') else 0
    extra=cat(16+dx,168+dy,16,score)+cat(56+dx,168+dy,-16,score) if args.players==4 else bytes(56)
    write('cats', cat(16+dx, 40+dy, 16, score) + cat(56+dx, 88+dy, -16, score)+extra)
    if args.smoothing:
        actor=bytearray(cat(176+dx,136,16,score)); actor[8]=1; actor[18]=3
        write('cats',actor + cat(56+dx,88+dy,-16,score)+extra)
    write('enemies', b''.join(enemy(96+j*32+dx, 136+dy, flip, j % 3) for j in range(4)))
    for key, value in dict(mode=1, players=args.players, playerCount=args.players, paused=0, wave=12,
            phaseIndex=11, group=9, bonus=0, phaseDone=0, spawned=5, quota=5,
            defeated=0, bell=3, flashTimer=0, frozenMask=0, soundEvent=0).items():
        write(key, value)
    write('botHumanMask', (1<<min(args.humans,args.players))-1)
    word('spawnTimer', 500)
    word('ticks', 24 + i)
    write('ice', bytes(14))
    write('hazards', bytes(18))
    write('sparkles', bytes(6))
    if name == 'overlays_and_hud':
        # One changing ice bit exercises the production full platform repair.
        write('frozenMask', i & 1)
        write('flashTimer', 12)
        write('flashTop', 104)
        write('flashX', 80)
        write('sparkles', bytes([41+dx, 67+dy, 18-i%18, 177+dx, 163+dy, 18-i%18]))
        write('ice', body(80 + dx, 88 + dy) + bytes([1, 128, 2]) + struct.pack('<H', 255))
        write('hazards', struct.pack('<hhbbBH', (120+dx)*16, 175*16, 1, 1, 1, 600) +
              struct.pack('<hhbbBH', (200+dx)*16, 125*16, -1, -1, 1, 600))
        if args.players==4:
            write('hazards',struct.pack('<hhbbBH',(120+dx)*16,(185+dy)*16,1,0,1,600)+
                  struct.pack('<hhbbBH',(184+dx)*16,(73+dy)*16,-1,0,1,600))
            write('sparkles',bytes([41+dx,67+dy,18,177+dx,99+dy,18]))
    if name == 'bonus':
        write('bonus', 1)
        write('wave', 3)
        write('enemies', bytes(88))
        word('bonusMask', 1023 ^ (1 << (i % 10)))
        word('bonusTimer', 1200 - i * 3)
    if name == 'rebuild':
        write('renderedMode', 255)
    return dx, dy, flip

def align_render(dx, dy, flip):
    # Reapply positions after real physics so every alignment is actually drawn.
    cats = bytearray(read('cats', 112))
    cats[:9] = body(16+dx, 40+dy, 16)
    cats[28:37] = body(56+dx, 88+dy, -16)
    cats[14] = cats[42] = 0
    if args.prediction_grounded:
        cats[:9]=body(176+dx if args.smoothing else 16+dx,136 if args.smoothing else 184,16,1)
        cats[18]=3; cats[21]=0
    if args.players==4:
        cats[56:65]=body(16+dx,168+dy,16)
        cats[84:93]=body(56+dx,168+dy,-16)
        cats[70]=cats[98]=0
    write('cats', cats)
    enemies = bytearray(read('enemies', 88))
    for j in range(4):
        enemies[j*22:j*22+9] = body(96+j*32+dx, 136+dy, -16 if flip & 1 else 16)
    write('enemies', enemies)

def measure(name, i):
    start = run_to(START)
    assert start['pc'] == START, start
    start_phase = list(read('sync_phase', 2))
    align = prepare(name, i) if name != 'natural' else None
    if args.online_check or args.dropin_check:
        assert args.players==4 and align is not None
        # AVR layout: 42-byte UnMinimal, 3-byte UnPad, request[8], two
        # timestamps, then the seven adapter flags. SDK asserts its offsets.
        net=bytearray(72)
        net[0]=0xb1; net[1]=1; net[2]=0x80
        net[34]=6; net[35]=1; net[36]=7; net[37]=2
        net[42]=5; net[43]=1; net[44]=4
        struct.pack_into('<H',net,55,int.from_bytes(read('vsync_counter',2),'little')*17 & 65535)
        net[62]=63; net[63]=1
        net[60]=2; net[61]=1; net[65]=4
        if args.prediction:
            pad=1 if args.prediction_grounded else 5
            net[66]=5; net[67:72]=bytes([pad]*5)
            write('previewAge',0); write('previewLive',bytes([pad,0]))
            smooth=bytearray(22)
            if args.smoothing:
                dx=align[0]
                struct.pack_into('<Hhh',smooth,0,(int.from_bytes(read('ticks',2),'little')+1)&65535,
                    (179+dx)*16,(180+dx)*16)
                smooth[6:11]=bytes([136,136,64,2,3])
            write('previewSmooth',smooth)
        transport_mode=2
        if args.dropin_check:
            net=bytearray(72);net[0]=0xb1;net[1]=1;net[2]=0x80
            net[34]=6;net[35]=1;net[36]=7;net[37]=9
            struct.pack_into('<H',net,42,int.from_bytes(read('vsync_counter',2),'little')*17 & 65535)
            net[44]=6;net[45]=1;net[46]=(1<<min(args.humans,4))-1;net[47]=1
            net[61]=2;net[63]=63;net[64]=1;net[65]=2
            if args.prediction:net[62]=5;net[56:61]=bytes([pad]*5)
            write('catOwners',0xe4);transport_mode=3
            if args.two_owned:
                write('botHumanMask',7);write('catOwners',4);word('botInputs',1<<14)
                net[46]=3;net[47]=1
                net[3]=128|5|(5<<4);net[4]=2
                if args.prediction:
                    net[56:61]=bytes([128|pad|(pad<<4)]*5)
                    write('previewLive',bytes([pad,pad]))
        write('kittyTransport',net); write('kittyTransportMode',transport_mode); write('netStepped',0); write('startGuard',0)
    # Measure all real input/gameplay work, not only the sprite blitter.
    at_render = run_to(RENDER)
    if align:
        align_render(*align)
        if args.both_parities:
            word('vsync_counter',i&1)
        if args.pcm_events:
            write('soundEvent', (5, 8, 7)[i % 3])
    cmd(f'BREAK SET {SCANOUT}')
    end = run_to(END)
    missed = end['pc'] == SCANOUT
    if missed:
        deadline = end
        cmd(f'BREAK CLEAR {SCANOUT}')
        end = run_to(END)
        end_phase = list(read('sync_phase', 2))
    else:
        assert end['pc'] == END, end
        end_phase = list(read('sync_phase', 2))
        cmd(f'BREAK CLEAR {SCANOUT}')
        deadline = run_to(SCANOUT)
    tiles = read('free_tile_index')[0]
    cycles = (end['cycle'] - start['cycle']) & 0xffffffff
    margin = ((deadline['cycle'] - end['cycle'] + 0x80000000) & 0xffffffff) - 0x80000000
    records.append(dict(scenario=name, sample=i, elapsed_cycles=cycles,
        gameplay_cycles=(at_render['cycle']-start['cycle']) & 0xffffffff,
        margin_cycles=margin, missed=missed, ram_tiles=tiles))
    records[-1].update(start_cycle=start['cycle'], start_phase=start_phase, end_phase=end_phase)
    if args.online_check or args.dropin_check:
        write('kittyTransportMode',0)
    if missed:
        run_to(SCANOUT)  # Start the next sample after a complete scanout, as on success.
    return records[-1]

try:
    client.wait_ready(15)
    cmd(f'LOAD_ROM WAIT {rom_dir / "KittyBros.uze"}')
    cmd(f'LOAD_SYMBOLS {rom_dir / "KittyBros.elf"}')
    cmd('BREAK CLEAR ALL')
    cmd('RUN_FRAMES 360')
    client.wait_run_complete(timeout=30)
    cmd('SET_INPUT 0 32 10')
    cmd('RUN_FRAMES 10'); client.wait_run_complete()
    cmd('CLEAR_INPUT 0')
    cmd('RUN_FRAMES 3'); client.wait_run_complete()
    cmd('SET_INPUT 0 8 10')
    cmd('RUN_FRAMES 10'); client.wait_run_complete()
    cmd('CLEAR_INPUT 0')
    assert read('players')[0] == 4 and read('mode')[0] == 1, {'players':list(read('players')),'mode':list(read('mode')),'vsync':list(read('vsync_counter',2)),'previous':list(read('previous',8))}
    for name, count in [('natural', args.natural), ('six_actors', args.samples*4),
            ('hud_changes', args.samples), ('overlays_and_hud', args.samples*4),
            ('bonus', args.samples), ('rebuild', args.samples)]:
        if args.case and args.case!=name:
            continue
        if args.both_parities and name!='natural':
            count*=2
        first = len(records)
        if count and name not in ('natural', 'rebuild'):
            measure(name, 0)
            records.pop()  # Warm the screen/HUD; rebuilds are tested separately.
        for i in (args.sample_index if args.sample_index and name!='natural' else range(count)):
            if name == 'natural' and i % 60 == 0:
                cmd(f'SET_INPUT 0 {129 if i % 120 else 65} 60')
                cmd(f'SET_INPUT 1 {65 if i % 120 else 129} 60')
            measure(name, i)
            if (i+1) % 64 == 0:
                print(f'  {name}: {i+1}/{count}', flush=True)
        subset = records[first:]
        if subset:
            print(f'{name}: {len(subset)} frames, {sum(r["missed"] for r in subset)} missed, '
                  f'min margin {min(r["margin_cycles"] for r in subset)} cycles, '
                  f'max {max(r["ram_tiles"] for r in subset)} RAM tiles', flush=True)
        cmd(f'SCREENSHOT {output / (name + ".bmp")}')
    cmd('QUIT')
    process.wait(timeout=10)
finally:
    report = dict(rom_sha256=rom_hash, clock_hz=28636360,
        breakpoints=dict(start=START, render=RENDER, end=END, scanout=SCANOUT), records=records)
    (output/'results.json').write_text(json.dumps(report, indent=2)+'\n')
    client.close()
    if process.poll() is None:
        process.terminate()
        process.wait(timeout=10)
misses = sum(r['missed'] for r in records)
print(f'TOTAL: {len(records)} measured frames, {misses} missed deadlines', flush=True)
if misses and not args.allow_misses:
    raise SystemExit(1)
