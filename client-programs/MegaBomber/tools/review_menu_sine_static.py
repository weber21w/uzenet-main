#!/usr/bin/env python3
"""Separate sine-loop seam and frame-clock changes using private AVR auditions."""
import binascii,hashlib,json,struct,zlib
from pathlib import Path
import numpy as np
from capture_midi_soundbank import Capture,ROOT,symbols
from compare_menu_without_bass_native import capture

OUT=ROOT/'build/midi-sine-static';OUT.mkdir(parents=True,exist_ok=True)
assert hashlib.sha256((ROOT/'build/resident-midi-network-pipeline/MGABMBER.UZE').read_bytes()).hexdigest()=='c395305f90e53847375510eb47f5bc41bfbb7f3a507ac9786f7e91322be26de7', 'This diagnostic requires the unmodified build 30 baseline; use review_menu_sine_compiled.py for build 31'
fit=json.loads((ROOT/'tools/audio_review/fit.json').read_text())
original=list(fit['waves'][1]);periodic=list(original)
# The final source-loop interval was held at its last sample by np.interp.
# Interpolate that interval to the first sample, keeping the other 249 cells.
for i in range(1,8):periodic[248+i]=round(original[248]+(original[0]-original[248])*i/8)
assert sum(a!=b for a,b in zip(original,periodic))==7

class SineWaveCapture(Capture):
    def __init__(self,out):
        super().__init__(out,'periodic-loop')
        self.baseline_sha=self.rom_sha
        self.override=bytearray((ROOT/'.resident-midi-network-pipeline-map2/resident.bin').read_bytes().ljust(61440,b'\xff'))
        sy=symbols(ROOT/'.resident-midi-network-pipeline-map2/resident.elf');at=sy['waves']+256
        assert self.override[at:at+256]==bytes(v&255 for v in original)
        self.override[at:at+256]=bytes(v&255 for v in periodic)
        rom=bytearray(self.rom);uze=3*61952
        rom[uze+512:uze+61952]=self.override
        struct.pack_into('<I',rom,uze+334,zlib.crc32(self.override))
        report=json.loads((ROOT/'build/resident-midi-network-pipeline/build-report.json').read_text())
        meta_at=(report['metadata_first_sector']+2)*512;meta=bytearray(rom[meta_at:meta_at+512]);page=at//256
        struct.pack_into('<H',meta,16+page*2,binascii.crc_hqx(self.override[page*256:(page+1)*256],0xffff))
        struct.pack_into('<H',meta,510,binascii.crc_hqx(meta[:510],0xffff));rom[meta_at:meta_at+512]=meta
        self.rom=bytes(rom);self.rom_sha=hashlib.sha256(self.rom).hexdigest()
    def image_for(self,m):
        return bytes(self.override)if m==2 else(ROOT/f'.resident-midi-network-pipeline-map{m}/resident.bin').read_bytes().ljust(61440,b'\xff')
    def select(self,m):
        if m=='title':return super().select(m)
        self.sy=symbols(ROOT/f'.resident-midi-network-pipeline-map{m}/resident.elf');self.image=self.image_for(m)
        assert self.emu.cmd('GET_ROM_INFO')['live_flash_crc32']==zlib.crc32(self.image)
    def overlay(self,m):
        image=self.image_for(m)
        for _ in range(80):
            self.emu.frames(30)
            if self.emu.block('FLASH',5142,1)==bytes([m])and self.emu.cmd('GET_ROM_INFO')['live_flash_crc32']==zlib.crc32(image):
                self.select(m)
                if m==29 and self.read('guistate')[0]in(8,9):return
                if m!=29 and self.read('gamestate')[0]&2 and not self.read('gamestate')[0]&16:return
        raise AssertionError(('overlay timeout',m))

rows=[]
with Capture(OUT,'current-wave')as cap:
    cap.arena();cap.emu.frames(180);hook=(cap.sy['MixSound']+4)//2
    for name,kwargs in [('Sine_solo_current',{'only':{55}}),('Menu_current',{}),
                        ('Menu_sine_clock_smooth',{'timing_programs':{55}})]:
        _,row=capture(cap,hook,name,660,**kwargs);rows.append(row)
with SineWaveCapture(OUT)as cap:
    cap.arena();cap.emu.frames(180);hook=(cap.sy['MixSound']+4)//2
    for name,kwargs in [('Menu_sine_loop_smooth',{}),('Menu_sine_loop_and_clock_smooth',{'timing_programs':{55}})]:
        _,row=capture(cap,hook,name,660,**kwargs);rows.append(row)
    assert cap.emu.cmd('GET_ROM_INFO')['live_flash_crc32']==zlib.crc32(cap.image)
    variants_sha=cap.rom_sha
report={'passed':True,'baseline_game_rom_sha256':cap.baseline_sha,'private_wave_variant_sha256':variants_sha,
        'production_rom_unchanged':hashlib.sha256((ROOT/'build/resident-midi-network-pipeline/MGABMBER.UZE').read_bytes()).hexdigest()==cap.baseline_sha,
        'source_score_and_envelopes_unchanged':True,'wave_cells_changed':7,
        'old_sine_join_step':original[0]-original[-1],'new_sine_join_step':periodic[0]-periodic[-1],
        'largest_original_interior_step':max(abs(a-b)for a,b in zip(original,original[1:])),
        'recordings':rows,'private_variant_wave':periodic,
        'fixture':'Wave experiment changes only the last interpolation interval in one private arena image, with valid UZE/page/header CRCs. Clock experiment changes private SRAM steps/phase only for program 55. Neither is installed in the game.'}
(OUT/'verification.json').write_text(json.dumps(report,indent=2)+'\n');print('PASS',report,flush=True)
