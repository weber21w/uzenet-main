"""Measure gameplay updates per emulated CPU second, not debugger wall time.

Uses a fixed local run seed for a comparable floor. No networking or TLS profiles.
"""
import json, os, socket, subprocess, sys, time, hashlib
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT.parent / 'SFA2/tools'))
from emulator_api import Api

folder = Path(sys.argv[1]).resolve()
symbols = {}
for line in subprocess.check_output(['avr-nm', str(folder/'CatacombsOfTheDamned.elf')], text=True).splitlines():
    p = line.split()
    if len(p) == 3: symbols[p[2]] = int(p[0], 16)
with socket.socket() as sock:
    sock.bind(('127.0.0.1', 0)); port = sock.getsockname()[1]
(folder/'config.cfg').write_text('FrameRateLimiter=0\nSpiRamPagesMode=8\nAudioMasterVolume=0\n')
log = (folder/'emulator.log').open('w')
proc = subprocess.Popen([str(ROOT/'default/network-live/emulator/cuzebox'), '--headless', '--paused', '--config', str(folder/'config.cfg'), '--api-port', str(port), str(folder/'CATACMEX.UZE')], cwd=folder, stdout=log, stderr=log, env=dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy'))
api = None
try:
    for _ in range(100):
        try: api = Api(port, False); break
        except OSError: time.sleep(.1)
    assert api
    api.sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
    def value(name, size=1): return int.from_bytes(api.memory('SRAM', symbols[name], size), 'little')
    api.command(f'RUN_TO {symbols["Menu_Draw"]//2}'); api.wait()
    api.command(f'WRITE_MEM SRAM {(symbols["Game_localRandomState"] & 4095)} 52 18')
    api.command('SET_INPUT 0 256 4'); api.frames(4); api.command('SET_INPUT 0 0 1')
    api.command(f'BREAK SET {symbols["Game_Draw"]//2}')
    for _ in range(500):
        api.frames(30)
        if value('Game_state') == 3: break
        api.command('BREAK CLEAR ALL'); api.command('STEP_INTO'); api.wait()
        api.command(f'BREAK SET {symbols["Game_Draw"]//2}')
    assert value('Game_state') == 3
    assert value('Sounds_streamReady') == 1
    if 'vm23_line' in symbols:
        assert symbols['vm23_line'] % 32 == 0, 'Alternating scanline buffers must be aligned to 32 bytes'
    music = (ROOT/'default/CATACMBS.DAT').read_bytes()[512:512+6756]
    assert api.memory('SPIRAM', 0, len(music)) == music, 'SPI music differs from bundled data'
    pvs_hash = hashlib.sha256(api.memory('SPIRAM', 65536, 63360)).hexdigest()
    map_hash = hashlib.sha256(api.memory('SRAM', symbols['Map_level'], 384)).hexdigest()
    results = []
    for name, buttons in [('stationary', 0), ('turning', 128), ('firing', 256)]:
        start = value('Game_globalTickFrame', 2)
        frame = api.command('GET_STATE')['frame']
        cycle = api.command('READ_REGS')['cycle']
        for _ in range(180):
            api.command(f'SET_INPUT 0 {buttons} 30')
            api.command('BREAK CLEAR ALL'); api.command('STEP_INTO'); api.wait()
            api.command(f'BREAK SET {symbols["Game_Draw"]//2}')
            api.frames(30)
            assert value('Game_state') == 3
        end_frame = api.command('GET_STATE')['frame']
        cycles = (api.command('READ_REGS')['cycle'] - cycle) & 0xffffffff
        ticks = (value('Game_globalTickFrame', 2)-start) & 65535
        assert ticks == 180, ('Benchmark must advance one update per draw', ticks)
        results.append(dict(scene=name, updates=ticks, debugger_frames=end_frame-frame, cpu_cycles=cycles, fps=ticks*28636360/cycles, state=value('Game_state'), player_state=api.memory('SRAM', symbols['Game_players'], 32).hex()))
        print(json.dumps(results[-1]), flush=True)
        api.screenshot(folder/f'{name}.png')
        if 'vm23_spi_ready' in symbols:
            assert value('vm23_spi_pending') == 0, 'Draw starts before upload completes'
            work = api.memory('SRAM', symbols['sBuffer'], 1024)
            invert = 255 if value('invert_flag') else 0
            expected = bytes(sum(((work[x + bit + (y//8)*128] >> (y%8)) & 1) << (7-bit)
                                 for bit in range(8)) ^ invert
                             for y in range(64) for x in range(0,128,8))
            front = value('vm23_front_high') << 8
            assert api.memory('SPIRAM', front, 1024) == expected, 'SPI framebuffer differs from work buffer'
    assert api.memory('SPIRAM', 0, len(music)) == music, 'SPI video corrupted music'
    assert hashlib.sha256(api.memory('SPIRAM', 65536, 63360)).hexdigest() == pvs_hash, 'SPI video corrupted PVS'
    loop_verified = False
    if '--music-loop' in sys.argv:
        api.command('BREAK CLEAR ALL')
        api.command('SET_INPUT 0 0 1')
        previous = value('songPos', 2)
        for _ in range(80):
            api.frames(300)
            assert value('Game_state') == 3, 'Game ended during music loop check'
            position = value('songPos', 2)
            if position < previous:
                loop_verified = True
                break
            previous = position
        assert loop_verified, 'Music did not complete a loop within 24,000 video frames'
    stalls = value('songStalls', 2) if 'songStalls' in symbols else None
    if stalls is not None:
        assert stalls == 0, ('Music stream stalled', stalls)
    result = dict(rom_sha256=hashlib.sha256((folder/'CATACMEX.UZE').read_bytes()).hexdigest(),
                  map_hash=map_hash, pvs_hash=pvs_hash, spi_data_verified=True,
                  music_stalls=stalls, music_loop_verified=loop_verified, scenes=results)
    (folder/'result.json').write_text(json.dumps(result, indent=2))
    print(json.dumps(result, indent=2), flush=True)
finally:
    if api:
        try: api.command('QUIT'); api.close()
        except Exception: pass
    try: proc.wait(timeout=5)
    except subprocess.TimeoutExpired: proc.terminate(); proc.wait()
    log.close()

