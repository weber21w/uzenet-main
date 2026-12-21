#!/usr/bin/env python3
"""Install the title/menu envelope profile and regenerate its score mix."""
import json,shutil,subprocess,sys
from pathlib import Path
from finish_midi_audio import write_assets

ROOT=Path(__file__).resolve().parents[1]
def main():
 profile=json.loads((ROOT/'data/music/menu_title_envelopes.json').read_text())
 fit=json.loads((ROOT/'tools/audio_review/fit.json').read_text())
 fit['patches'].update(profile['patches'])
 out=ROOT/'build/midi-menu-envelopes/assets';out.mkdir(parents=True,exist_ok=True)
 write_assets(fit,(ROOT/'data/patches.inc').read_text(),out)
 for name,dest in [('patches.inc','data/patches.inc'),('midi_waves.inc','data/midi_waves.inc'),('fit.json','tools/audio_review/fit.json'),('percussion_patches.inc','data/music/percussion_patches.inc'),('hurry_voice_wave.inc','data/music/hurry_voice_wave.inc'),('pause_pitch_steps.inc','data/music/pause_pitch_steps.inc')]:
  shutil.copy2(out/name,ROOT/dest)
 subprocess.run([sys.executable,ROOT/'tools/build_music.py'],cwd=ROOT,check=True)
 print('Applied title percussion at 65%, four instrument decays, and menu sine program 55')
if __name__=='__main__':main()
