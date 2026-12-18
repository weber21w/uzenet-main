#!/usr/bin/env python3
"""Replay original-ROM movie to the measured CPU-OAM footprint peak, read only."""
from hashlib import sha256
import json
import os
from pathlib import Path
import select
import shutil
import subprocess
import time

from rom import ROOT, Rom, source_rom, write_if_changed


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def main():
    demand = ROOT/'data/analysis/rgb-tile-demand/report.json'
    d = json.loads(demand.read_text())
    movie_report = ROOT/'data/tas/report.json'
    m = json.loads(movie_report.read_text())
    movie = ROOT/m['canonical_fm2']
    ram = ROOT/'data/tas/reference/frame-ram.bin'
    assert d['passed'] and m['passed']
    assert digest(ram) == d['capture_ram_sha256']
    assert digest(movie) == m['canonical_fm2_sha256']
    assert Rom.read(source_rom()).digest == d['rom_sha256'] == m['rom_sha256']
    index = d['peak']['capture_index']
    target = d['peak']['movie_frame_after']
    assert target == index+1
    fceux = Path('/usr/games/fceux')
    xvfb = Path(shutil.which('Xvfb') or ROOT/'data/reference/host-tools/unpacked/usr/bin/Xvfb')
    inputs = {str(p): digest(p) for p in (Path(__file__).resolve(), demand, movie_report,
              movie, ram, source_rom(), fceux, xvfb, ROOT/'tools/fceux_realpath.c')}
    out = ROOT/'data/rgb/peak'
    out.mkdir(parents=True, exist_ok=True)
    report_path = out/'report.json'
    if report_path.exists():
        previous = json.loads(report_path.read_text())
        if previous['sources'] == inputs and all(digest(out/p) == h for p,h in previous['outputs'].items()):
            print(f'Original-ROM RGB peak capture verified: movie frame {target}', flush=True)
            return
    shim = out/'realpath.so'
    subprocess.run(['cc','-shared','-fPIC','-Wall','-Wextra','-Werror',str(ROOT/'tools/fceux_realpath.c'),'-o',str(shim)], check=True)
    shutil.copyfile(source_rom(), out/'source.nes')
    lua = f'''local root={json.dumps(str(out))}
assert(movie.play({json.dumps(str(movie))},true))
assert(movie.active() and movie.readonly())
emu.speedmode('maximum')
local count=0
while count<{target} do
 local before=emu.framecount()
 emu.frameadvance()
 local after=emu.framecount()
 if after~=before then
  assert(after==before+1)
  count=count+1
  if count%600==0 then
   local p=assert(io.open(root..'/progress','w'));p:write(count);p:close()
  end
 end
end
assert(emu.framecount()=={target})
local cpu=assert(io.open(root..'/peak.cpu','wb'))
cpu:write(memory.readbyterange(0,2048));cpu:close()
local bytes={{}}
for address=0,16383 do bytes[#bytes+1]=string.char(ppu.readbyte(address)) end
local video=assert(io.open(root..'/peak.ppu','wb'));video:write(table.concat(bytes));video:close()
local done=assert(io.open(root..'/done','w'));done:write(count);done:close()
'''
    write_if_changed(out/'capture.lua', lua)
    (out/'done').unlink(missing_ok=True)
    display = process = None
    with (out/'xvfb.log').open('w') as xlog, (out/'fceux.log').open('w') as log:
        try:
            display = subprocess.Popen([str(xvfb),'-displayfd','1','-screen','0','800x600x24','-nolisten','tcp'],stdout=subprocess.PIPE,stderr=xlog)
            if not select.select([display.stdout], [], [], 5)[0]:
                raise TimeoutError('Private Xvfb startup')
            number = display.stdout.readline().decode().strip()
            assert number.isdecimal()
            env = dict(os.environ, DISPLAY=':'+number, QT_QPA_PLATFORM='xcb',
                       SDL_VIDEODRIVER='x11', LD_PRELOAD=str(shim))
            process = subprocess.Popen([str(fceux),'--no-config','1','--sound','0','--pal','0',
                      '--newppu','0','--loadlua',str(out/'capture.lua'),str(out/'source.nes')],
                      cwd=out, env=env, stdout=log, stderr=log)
            while not (out/'done').exists():
                if process.poll() is not None:
                    raise RuntimeError('FCEUX exited before peak capture')
                time.sleep(.05)
        finally:
            if process is not None and process.poll() is None:
                process.terminate()
                try:
                    process.wait(timeout=2)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait(timeout=5)
            if display is not None:
                display.terminate(); display.wait(timeout=5); display.stdout.close()
    raw = ram.read_bytes()
    expected = raw[8+index*2076+28:8+(index+1)*2076]
    assert (out/'peak.cpu').read_bytes() == expected, 'Peak replay differs from original captured CPU state'
    assert len((out/'peak.ppu').read_bytes()) == 16384
    assert all(digest(Path(p)) == h for p,h in inputs.items())
    report = dict(passed=True, scope=__doc__, sources=inputs, rom_sha256=d['rom_sha256'],
                  movie_frame=target, capture_index=index, cpu_matches_full_trace=True,
                  read_only_movie=True, hardware_dma_oam_captured=False,
                  author_run_synchronization_qualified=False, native_gameplay_verified=False,
                  captures={p:digest(out/p) for p in ('peak.cpu','peak.ppu')},
                  outputs={p:digest(out/p) for p in ('peak.cpu','peak.ppu','capture.lua')})
    write_if_changed(report_path, json.dumps(report, indent=2)+'\n')
    print(f'PASS original-ROM peak: movie frame {target}, CPU matches full trace exactly', flush=True)


if __name__ == '__main__':
    main()
