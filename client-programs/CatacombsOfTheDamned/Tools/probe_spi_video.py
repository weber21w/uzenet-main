"""Validate the experimental SPI scanout's timing and save a menu capture."""
import json, os, socket, subprocess, sys, time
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
    api.command('SCANLINE_PROFILE ENABLE')
    api.frames(900)
    print(api.command('GET_STATE'),api.command('READ_REGS'), flush=True)
    timing = api.command('SCANLINE_PROFILE ROWS 0 270')
    (folder/'timing.json').write_text(json.dumps(timing))
    assert symbols['vm23_line'] % 32 == 0
    assert all(row['valid'] for row in timing['rows'][51:179])
    assert all(row['line_cycles'] == 1820 for row in timing['rows'] if row['valid']), 'Scanline cadence changed'
    print('state',value('Game_state'),'ready',value('vm23_spi_ready'),'pending',value('vm23_spi_pending'),'epoch',value('vm23_spi_epoch'),flush=True)
    api.screenshot(folder/'video-diagnostic.png')
    (folder/'ram.bin').write_bytes(api.memory('SRAM',0,4096))
    (folder/'spi.bin').write_bytes(api.memory('SPIRAM',0x8000,2048))
finally:
    if api:
        try: api.command('QUIT'); api.close()
        except Exception: pass
    try: proc.wait(timeout=5)
    except subprocess.TimeoutExpired: proc.terminate(); proc.wait()
    log.close()



