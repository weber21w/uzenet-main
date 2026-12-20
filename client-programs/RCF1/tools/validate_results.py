"""Exercise the compiled results state, generated graphics and finish cue."""
from pathlib import Path
import re, shutil, subprocess, tempfile, sys, json, hashlib
R=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as d:
    exe=Path(d)/'results'
    subprocess.run([shutil.which('gcc'),'-O2','-std=c99','-Wall','-Wextra','-Werror',
        '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
        '-Itools/nes_equiv/shim','-I.','tools/results_host_test.c','rcp_results.c','-o',str(exe)],cwd=R,check=True)
    subprocess.run([str(exe)],check=True)
h=(R/'assets/results_assets.h').read_text()
bank=(R/'assets/results_bank.bin').read_bytes()
num=lambda name:int(re.search(name+r'\s+(0x[0-9a-f]+|\d+)',h)[1],0)
assert len(bank)==num('RCP_RESULTS_SECTORS')*512
assert sum(bank)&65535==num('RCP_RESULTS_SUM16')
game=(R/'RcProAm.c').read_text()
assert 'RcpExpandCar3(rcproam_vm_edge_pixels+64u,rcproam_car_frames_lz+pgm_read_word(' in game
assert 'SetRenderingParameters(FIRST_RENDER_LINE,0);' in game
assert 'while(!results.complete) finish_simulate(phys,frame++);' in game
assert game.index('if(!M18AudioSfxBusy()){',game.index('if(race_phase==RACE_FINISHED'))<game.index('SetRenderingParameters(FIRST_RENDER_LINE,0);')
assert num('RCP_RESULTS_ART_SPI')==num('RCP_RESULTS_SPI')
assert num('RCP_RESULTS_LAYOUT_SPI')==num('RCP_RESULTS_SPI')+2048
layout=bank[num('RCP_RESULTS_LAYOUT_SPI')-num('RCP_RESULTS_SPI'):][:800]
assert len(layout)==800 and all(v<6 or 128<=v<160 for v in layout)
assert layout[23*32+11]==158 and layout[23*32+13:23*32+16]==bytes(128+'ABCEILMNOPRSTY0123456789'.index(c) for c in 'EST')
assert 'RCP_MODE_PADS' not in (R/'rcp_frontend.h').read_text()
sys.path.insert(0,str(R/'tools'))
from adpcm_codec import decode_precedent
audioh=(R/'audio/title_adpcm4.h').read_text()
records=[tuple(map(int,r)) for r in re.findall(r'\{(\d+)UL,(\d+)U,(\d+)UL\}',audioh)]
music_count=int(re.search(r"M18_ADPCM_SEG_COUNT (\d+)U",audioh)[1])
offset,pairs,samples=records[music_count+6]
image=(R/'audio/title.ad4').read_bytes()
pcm=decode_precedent(image[offset:offset+pairs*2],2,samples)
metadata=json.loads((R/'audio/finish_jingle.json').read_text())
assert samples==metadata['samples'] and pairs==metadata['pairs']
assert hashlib.sha256((R/'audio/finish.mp3').read_bytes()).hexdigest()==metadata['source_sha256']
assert hashlib.sha256(image[offset:offset+pairs*2]).hexdigest()==metadata['packed_sha256']
assert 0<samples/15180<34.5 and max(abs(s-128) for s in pcm)<=52
print('PASS results SD checksum/layout, flash car source, black-screen solo completion, solo menu and supplied MP3 finish jingle')
