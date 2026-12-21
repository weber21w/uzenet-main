#!/usr/bin/env python3
"""Check the louder mixes with retained oscillator/noise phases in native AVR."""
import json,zlib
from pathlib import Path
from capture_midi_soundbank import Capture,ROOT

out=ROOT/'build/midi-menu-balance/headroom';out.mkdir(exist_ok=True)
phases=[(12345,53117,32001,1001),(65535,3,17321,49999),(0,16384,32768,49152)]
results=[];sha=None
for index,values in enumerate(phases):
 with Capture(out,'phase'+str(index))as cap:
  sha=cap.rom_sha
  for label,fields in [('TITLE',1410),('SETUP',2907)]:
   if label=='SETUP':cap.arena()
   cap.song(label)
   for channel,value in zip((0,1,2,4),values):
    cap.write_at('SRAM',cap.sy['mixer']+channel*6+3,[value&255,value>>8])
   cap.write_at('SRAM',cap.sy['mixer']+22,[index*127])
   cap.emu.cmd('AUDIO_DEBUG ENABLE');cap.emu.cmd('AUDIO_DEBUG CLEAR')
   for first in range(0,fields,240):cap.emu.frames(min(240,fields-first))
   status=cap.emu.cmd('AUDIO_DEBUG STATUS');cap.emu.cmd('AUDIO_DEBUG DISABLE')
   assert status['event_total']==fields*253,status
   assert cap.emu.cmd('GET_ROM_INFO')['live_flash_crc32']==zlib.crc32(cap.image)
   row={'song':label,'phases':values,'native_DAC_writes':status['event_total'],
        'rail_samples':status['rail_low_total']+status['rail_high_total'],
        'peak_distance_from_128':status['peak_distance']}
   results.append(row);print(row,flush=True)
report={'passed':all(r['rail_samples']==0 for r in results),'rom_sha256':sha,'checks':results}
(out/'verification.json').write_text(json.dumps(report,indent=2)+'\n')
assert report['passed'],results
