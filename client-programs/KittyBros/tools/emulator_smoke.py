"""Optional real-AVR smoke run using CUzeBox's headless localhost API."""
import json
import os
from pathlib import Path
import socket
import subprocess
import sys

sys.dont_write_bytecode = True
root = Path(__file__).resolve().parents[1]
exe = Path(sys.argv[1]).resolve()
sys.path.insert(0, str(exe.parent / 'tools'))
from cuzebox_api import CUzeBoxApi

output = root / 'build/mode13-emulator'
output.mkdir(parents=True, exist_ok=True)
(output / 'config.cfg').write_text('ApiServer=0\nApiServerPort=7431\nFrameRateLimiter=0\n')
with socket.socket() as probe:
    probe.bind(('127.0.0.1', 0))
    port = probe.getsockname()[1]
env = dict(os.environ, SDL_VIDEODRIVER='invalid-headless-test', SDL_AUDIODRIVER='invalid-headless-test')
process = subprocess.Popen([str(exe), '--headless', '--paused', '--api-port', str(port)],
                           cwd=output, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                           creationflags=subprocess.CREATE_NO_WINDOW if os.name == 'nt' else 0)
client = CUzeBoxApi(port=port)
try:
    client.wait_ready(15)
    def command(text):
        result = client.command(text)
        assert result.get('ok'), (text, result)
        return result
    def run(frames):
        command(f'RUN_FRAMES {frames}')
        return client.wait_run_complete(timeout=30)
    command(f'LOAD_ROM WAIT {root / "default/KittyBros.uze"}')
    command(f'LOAD_SYMBOLS {root / "default/KittyBros.elf"}')
    results = {}
    results['title'] = run(360)  # Kernel startup/controller detection precedes main.
    assert command('READ_SYMBOL mode')['value'] == 0
    command(f'SCREENSHOT {output / "title.bmp"}')
    command('SET_INPUT 0 32 10')  # Down: select two local cats.
    run(10)
    command('CLEAR_INPUT 0')
    run(3)
    command('SET_INPUT 0 8 10')  # SNES Start
    run(10)
    command('CLEAR_INPUT 0')
    results['play'] = run(180)
    assert command('READ_SYMBOL mode')['value'] == 1
    assert command('READ_SYMBOL players')['value'] == 2
    command(f'SCREENSHOT {output / "play.bmp"}')
    command('SET_INPUT 0 129 60')  # Right + B; P2 uses Left + B.
    command('SET_INPUT 1 65 60')
    results['moving'] = run(60)
    command('CLEAR_INPUT 0')
    command('CLEAR_INPUT 1')
    command(f'SCREENSHOT {output / "moving.bmp"}')
    for i in range(4):
        run(1)
        command(f'SCREENSHOT {output / f"moving-{i}.bmp"}')
    command('SET_INPUT 0 8 10')
    run(10)
    command('CLEAR_INPUT 0')
    run(3)
    assert command('READ_SYMBOL paused')['value'] == 1
    command(f'SCREENSHOT {output / "paused.bmp"}')
    results['registers'] = command('READ_REGS')
    results['vram'] = command('READ_MEM SRAM 0x900 128')
    (output / 'smoke.json').write_text(json.dumps(results, indent=2) + '\n')
    print(json.dumps({name: result for name, result in results.items() if name != 'vram'}, indent=2))
    command('QUIT')
    process.wait(timeout=10)
    assert process.returncode == 0
finally:
    client.close()
    if process.poll() is None:
        process.terminate()
        process.wait(timeout=10)
